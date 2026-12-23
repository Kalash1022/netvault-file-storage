#include "storage.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <unistd.h>

#define PASSWORD_ROUNDS 200000
static int username_valid(const char *s) {
    size_t n=strlen(s);
    if(n<3 || n>32) return 0;
    for(size_t i=0;i<n;i++) if(!((s[i]>='a'&&s[i]<='z')||(s[i]>='A'&&s[i]<='Z')||
        (s[i]>='0'&&s[i]<='9')||s[i]=='_'||s[i]=='-')) return 0;
    return 1;
}
static int derive(const char *password,const unsigned char salt[16],unsigned char out[32]) {
    return PKCS5_PBKDF2_HMAC(password,(int)strlen(password),salt,16,PASSWORD_ROUNDS,EVP_sha256(),32,out)==1;
}
int vault_init(Vault *v,const char *path) {
    memset(v,0,sizeof(*v)); v->users_fd=v->temp_fd=v->lock_fd=-1;
    pthread_mutex_init(&v->auth_lock,NULL); pthread_mutex_init(&v->fs_lock,NULL);
    if(mkdir(path,0700)<0 && errno!=EEXIST) return 0;
    int root=open(path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(root<0) return 0;
    v->lock_fd=openat(root,"server.lock",O_RDWR|O_CREAT|O_NOFOLLOW|O_CLOEXEC,0600);
    if(v->lock_fd<0||flock(v->lock_fd,LOCK_EX|LOCK_NB)<0) {
        fprintf(stderr,"Storage is already in use by another server, or cannot be locked.\n");
        close(root);return 0;
    }
    if((mkdirat(root,"users",0700)<0&&errno!=EEXIST)||
       (mkdirat(root,"transfers",0700)<0&&errno!=EEXIST)) { close(root);return 0; }
    v->users_fd=openat(root,"users",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    v->temp_fd=openat(root,"transfers",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    close(root);
    if(v->users_fd<0 || v->temp_fd<0) return 0;
    /* Startup happens before accepting clients: remove abandoned upload files only. */
    int scan=openat(v->temp_fd,".",O_RDONLY|O_DIRECTORY|O_CLOEXEC);
    DIR *dir=scan<0?NULL:fdopendir(scan);
    if(dir) {
        struct dirent *e;
        while((e=readdir(dir))) if(!strncmp(e->d_name,"upload-",7)) unlinkat(v->temp_fd,e->d_name,0);
        closedir(dir);
    } else if(scan>=0) close(scan);
    char db_path[4096];
    if(snprintf(db_path,sizeof(db_path),"%s/accounts.sqlite3",path)>=(int)sizeof(db_path)) return 0;
    if(sqlite3_open_v2(db_path,&v->db,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE|SQLITE_OPEN_FULLMUTEX,NULL)!=SQLITE_OK) {
        fprintf(stderr,"SQLite open: %s\n",v->db?sqlite3_errmsg(v->db):"allocation failed");return 0;
    }
    chmod(db_path,0600); sqlite3_busy_timeout(v->db,5000);
    const char *sql="PRAGMA journal_mode=WAL; PRAGMA synchronous=FULL;"
        "CREATE TABLE IF NOT EXISTS users (id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "username TEXT NOT NULL UNIQUE, salt BLOB NOT NULL, password_hash BLOB NOT NULL,"
        "created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP);";
    if(sqlite3_exec(v->db,sql,NULL,NULL,NULL)!=SQLITE_OK) {
        fprintf(stderr,"SQLite initialization: %s\n",sqlite3_errmsg(v->db));return 0;
    }
    return 1;
}
void vault_close(Vault *v) {
    if(v->db) sqlite3_close(v->db);
    if(v->users_fd>=0) close(v->users_fd);
    if(v->temp_fd>=0) close(v->temp_fd);
    if(v->lock_fd>=0) close(v->lock_fd);
    pthread_mutex_destroy(&v->auth_lock); pthread_mutex_destroy(&v->fs_lock);
}
int vault_register(Vault *v,const char *name,const char *password) {
    unsigned char salt[16],hash[32]; sqlite3_stmt *stmt=NULL; int result=NV_IO_ERROR;
    if(!username_valid(name)||strlen(password)<8||strlen(password)>128) return NV_BAD_REQUEST;
    if(RAND_bytes(salt,sizeof(salt))!=1 || !derive(password,salt,hash)) return NV_IO_ERROR;
    pthread_mutex_lock(&v->auth_lock);
    if(sqlite3_exec(v->db,"BEGIN IMMEDIATE",NULL,NULL,NULL)!=SQLITE_OK) goto done;
    if(sqlite3_prepare_v2(v->db,"INSERT INTO users(username,salt,password_hash) VALUES(?,?,?)",-1,&stmt,NULL)!=SQLITE_OK) goto rollback;
    sqlite3_bind_text(stmt,1,name,-1,SQLITE_TRANSIENT);
    sqlite3_bind_blob(stmt,2,salt,16,SQLITE_TRANSIENT);
    sqlite3_bind_blob(stmt,3,hash,32,SQLITE_TRANSIENT);
    int code=sqlite3_step(stmt); sqlite3_finalize(stmt);stmt=NULL;
    if(code!=SQLITE_DONE) { result=code==SQLITE_CONSTRAINT?NV_CONFLICT:NV_IO_ERROR; goto rollback; }
    char folder[64]; snprintf(folder,sizeof(folder),"%lld",(long long)sqlite3_last_insert_rowid(v->db));
    /* A crash before COMMIT may leave an empty, unassigned home directory. */
    if(mkdirat(v->users_fd,folder,0700)<0) {
        if(errno!=EEXIST||unlinkat(v->users_fd,folder,AT_REMOVEDIR)<0||mkdirat(v->users_fd,folder,0700)<0) goto rollback;
    }
    if(sqlite3_exec(v->db,"COMMIT",NULL,NULL,NULL)!=SQLITE_OK) {
        unlinkat(v->users_fd,folder,AT_REMOVEDIR); goto rollback;
    }
    result=NV_OK; goto done;
rollback:
    sqlite3_exec(v->db,"ROLLBACK",NULL,NULL,NULL);
done:
    if(stmt) sqlite3_finalize(stmt);
    pthread_mutex_unlock(&v->auth_lock); OPENSSL_cleanse(hash,sizeof(hash));
    return result;
}
int vault_login(Vault *v,const char *name,const char *password,long long *id) {
    unsigned char salt[16]={0},stored[32]={0},actual[32]; sqlite3_stmt *stmt=NULL;
    int found=0; long long user_id=0;
    if(!username_valid(name)||strlen(password)>128) return NV_UNAUTHORIZED;
    pthread_mutex_lock(&v->auth_lock);
    if(sqlite3_prepare_v2(v->db,"SELECT id,salt,password_hash FROM users WHERE username=?",-1,&stmt,NULL)==SQLITE_OK) {
        sqlite3_bind_text(stmt,1,name,-1,SQLITE_TRANSIENT);
        if(sqlite3_step(stmt)==SQLITE_ROW && sqlite3_column_bytes(stmt,1)==16 && sqlite3_column_bytes(stmt,2)==32) {
            user_id=sqlite3_column_int64(stmt,0); memcpy(salt,sqlite3_column_blob(stmt,1),16);
            memcpy(stored,sqlite3_column_blob(stmt,2),32); found=1;
        }
    }
    if(stmt) sqlite3_finalize(stmt);
    pthread_mutex_unlock(&v->auth_lock);
    int ok=derive(password,salt,actual) && found && CRYPTO_memcmp(actual,stored,32)==0;
    OPENSSL_cleanse(actual,sizeof(actual));
    if(!ok) return NV_UNAUTHORIZED;
    *id=user_id; return NV_OK;
}
int vault_user_root(Vault *v,long long id) {
    char name[64]; snprintf(name,sizeof(name),"%lld",id);
    return openat(v->users_fd,name,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
}
int vault_normalize(const char *input,char out[NV_PATH]) {
    size_t length=strlen(input),used=0;
    if(length>=NV_PATH) return 0;
    out[0]=0;
    for(size_t i=0;i<length;) {
        while(input[i]=='/') i++;
        size_t start=i;
        while(input[i]&&input[i]!='/') {
            unsigned char ch=(unsigned char)input[i];
            if(ch<32||ch==127||ch=='\\'||ch==':') return 0;
            i++;
        }
        size_t n=i-start;
        if(!n) break;
        if(n==1&&input[start]=='.') continue;
        if(n==2&&input[start]=='.'&&input[start+1]=='.') {
            if(!used) return 0;
            while(used&&out[used-1]!='/') used--;
            if(used) used--;
            out[used]=0;
            continue;
        }
        if(n>255||used+n+1>=NV_PATH) return 0;
        if(used) out[used++]='/';
        memcpy(out+used,input+start,n);used+=n;out[used]=0;
    }
    return 1;
}
int vault_directory(int root,const char *relative) {
    int fd=openat(root,".",O_RDONLY|O_DIRECTORY|O_CLOEXEC);
    if(fd<0) return -1;
    char copy[NV_PATH]; snprintf(copy,sizeof(copy),"%s",relative);
    char *save=NULL,*part=strtok_r(copy,"/",&save);
    while(part) {
        int next=openat(fd,part,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
        int saved=errno;close(fd);errno=saved;
        if(next<0) return -1;
        fd=next;part=strtok_r(NULL,"/",&save);
    }
    return fd;
}
int vault_parent(int root,const char *relative,char leaf[256]) {
    if(!*relative) { errno=EACCES;return -1; }
    char copy[NV_PATH];snprintf(copy,sizeof(copy),"%s",relative);
    char *last=strrchr(copy,'/');
    const char *name=last?last+1:copy;
    size_t length=strlen(name);
    if(length==0||length>=256) { errno=ENAMETOOLONG;return -1; }
    memcpy(leaf,name,length+1);
    if(last) { *last=0;return vault_directory(root,copy); }
    return vault_directory(root,"");
}
int vault_error(void) {
    if(errno==ENOENT) return NV_NOT_FOUND;
    if(errno==EEXIST||errno==ENOTEMPTY) return NV_CONFLICT;
    if(errno==ELOOP||errno==ENOTDIR||errno==EACCES||errno==EPERM) return NV_FORBIDDEN;
    if(errno==ENAMETOOLONG||errno==EINVAL) return NV_BAD_REQUEST;
    return NV_IO_ERROR;
}
int vault_list(int root,const char *relative,Json *j) {
    int fd=vault_directory(root,relative);if(fd<0) return vault_error();
    DIR *dir=fdopendir(fd);if(!dir) { close(fd);return NV_IO_ERROR; }
    json_add(j,"{\"path\":");char path[NV_PATH+1];snprintf(path,sizeof(path),"/%s",relative);json_string(j,path);
    json_add(j,",\"entries\":[");int count=0,result=NV_OK;struct dirent *e;
    errno=0;
    while((e=readdir(dir))) {
        if(!strcmp(e->d_name,".")||!strcmp(e->d_name,"..")) continue;
        struct stat st;
        if(fstatat(fd,e->d_name,&st,AT_SYMLINK_NOFOLLOW)<0) { result=NV_IO_ERROR;break; }
        if(!S_ISREG(st.st_mode)&&!S_ISDIR(st.st_mode)) continue;
        if(!nv_utf8((const unsigned char *)e->d_name,strlen(e->d_name))) continue;
        if(count>=2000) { result=NV_TOO_LARGE;break; }
        if(count++) json_add(j,",");
        json_add(j,"{\"name\":");json_string(j,e->d_name);
        json_format(j,",\"type\":\"%s\",\"size\":%llu,\"modified\":%lld}",
            S_ISDIR(st.st_mode)?"dir":"file",S_ISDIR(st.st_mode)?0ULL:(unsigned long long)st.st_size,(long long)st.st_mtime);
        errno=0;
    }
    if(errno && result==NV_OK) result=NV_IO_ERROR;
    closedir(dir);json_add(j,"]}");if(j->failed) result=NV_TOO_LARGE;return result;
}
