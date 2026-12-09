#include "protocol.h"
#include "storage.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/tcp.h>
#include <openssl/rand.h>
#include <openssl/crypto.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

#define MAX_CLIENTS 64
static Vault vault;
static volatile sig_atomic_t running=1;
static int slots[MAX_CLIENTS];
static pthread_mutex_t slots_lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t slots_empty=PTHREAD_COND_INITIALIZER;
static int active_clients=0;
typedef struct {
    int socket,root,slot,failures;
    long long user_id;
    char username[NV_NAME];
    int upload_fd,overwrite;
    char temp[80],destination[NV_PATH];
    uint64_t expected,received;
} Session;

static void stop_signal(int number) { (void)number;running=0; }
static const char *status_message(int code) {
    switch(code) {
    case NV_OK:return "OK";
    case NV_BAD_REQUEST:return "Invalid request, username or password format.";
    case NV_UNAUTHORIZED:return "Sign in first, or check your username and password.";
    case NV_FORBIDDEN:return "Path is outside your folder, invalid, or a symbolic link.";
    case NV_NOT_FOUND:return "File or folder was not found.";
    case NV_CONFLICT:return "Already exists, folder is not empty, or session is already signed in.";
    case NV_TOO_LARGE:return "File exceeds 100 MiB, directory exceeds 2000 entries, or frame is too large.";
    case NV_INTEGRITY:return "File size does not match; upload was discarded.";
    case NV_BUSY:return "Finish or cancel the current transfer first.";
    default:return "Server could not complete the operation.";
    }
}
static int reply(Session *s,unsigned op,int code) { return nv_reply(s->socket,(uint16_t)op,(uint16_t)code,status_message(code)); }
static void upload_abort(Session *s) {
    if(s->upload_fd>=0) close(s->upload_fd);
    s->upload_fd=-1;
    if(*s->temp) unlinkat(vault.temp_fd,s->temp,0);
    s->temp[0]=0;
    s->received=0;
}
static int path_argument(Reader *reader,char normalized[NV_PATH]) {
    char path[NV_PATH];
    return nv_string(reader,path,sizeof(path))&&vault_normalize(path,normalized);
}
static int target_check(int parent,const char *leaf,int overwrite) {
    struct stat st;
    if(fstatat(parent,leaf,&st,AT_SYMLINK_NOFOLLOW)==0) {
        if(!S_ISREG(st.st_mode)) return NV_FORBIDDEN;
        return overwrite?NV_OK:NV_CONFLICT;
    }
    return errno==ENOENT?NV_OK:vault_error();
}
static int upload_begin(Session *s,Reader *r) {
    char path[NV_PATH],leaf[256];unsigned char overwrite;
    uint64_t size;
    if(!path_argument(r,path)||!*path) return NV_FORBIDDEN;
    if(!nv_u64(r,&size)||!nv_bytes(r,&overwrite,1)||!nv_done(r)||overwrite>1) return NV_BAD_REQUEST;
    if(size>NV_MAX_FILE) return NV_TOO_LARGE;
    pthread_mutex_lock(&vault.fs_lock);
    int parent=vault_parent(s->root,path,leaf);
    int result=parent<0?vault_error():target_check(parent,leaf,overwrite);
    if(parent>=0) close(parent);
    pthread_mutex_unlock(&vault.fs_lock);
    if(result!=NV_OK) return result;
    unsigned char random[16];
    if(RAND_bytes(random,16)!=1) return NV_IO_ERROR;
    strcpy(s->temp,"upload-");
    for(int i=0;i<16;i++) snprintf(s->temp+7+2*i,3,"%02x",random[i]);
    s->upload_fd=openat(vault.temp_fd,s->temp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
    if(s->upload_fd<0) s->temp[0]=0;
    if(s->upload_fd<0) {
        upload_abort(s);return NV_IO_ERROR;
    }
    snprintf(s->destination,sizeof(s->destination),"%s",path);
    s->expected=size;s->received=0;s->overwrite=overwrite;
    return NV_OK;
}
static int upload_data(Session *s,const Frame *f) {
    if(f->length>NV_CHUNK||f->length>s->expected-s->received) { upload_abort(s);return NV_INTEGRITY; }
    size_t left=(size_t)f->length;const unsigned char *p=f->data;
    while(left) {
        ssize_t n=write(s->upload_fd,p,left);
        if(n<0&&errno==EINTR) continue;
        if(n<=0) { upload_abort(s);return NV_IO_ERROR; }
        p+=n;left-=(size_t)n;
    }
    s->received+=f->length;return NV_OK;
}
static int upload_commit(Session *s) {
    int result=s->received==s->expected?NV_OK:NV_INTEGRITY;
    if(result==NV_OK&&fsync(s->upload_fd)<0) result=NV_IO_ERROR;
    if(result==NV_OK) {
        pthread_mutex_lock(&vault.fs_lock);
        char leaf[256];int parent=vault_parent(s->root,s->destination,leaf);
        if(parent<0) result=vault_error();
        else {
            result=target_check(parent,leaf,s->overwrite);
            if(result==NV_OK && renameat(vault.temp_fd,s->temp,parent,leaf)<0) result=vault_error();
            if(result==NV_OK) { s->temp[0]=0;(void)fsync(parent); }
            close(parent);
        }
        pthread_mutex_unlock(&vault.fs_lock);
    }
    upload_abort(s);return result;
}
static int download_file(Session *s,Reader *r) {
    char path[NV_PATH],leaf[256];
    if(!path_argument(r,path)||!*path) return reply(s,NV_GET,NV_FORBIDDEN);
    if(!nv_done(r)) return reply(s,NV_GET,NV_BAD_REQUEST);
    pthread_mutex_lock(&vault.fs_lock);
    int parent=vault_parent(s->root,path,leaf),fd=-1,result=NV_OK;
    if(parent<0) result=vault_error();
    else { fd=openat(parent,leaf,O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);if(fd<0) result=vault_error();close(parent); }
    struct stat st;
    if(fd>=0&&(fstat(fd,&st)<0||!S_ISREG(st.st_mode))) result=NV_FORBIDDEN;
    if(result==NV_OK&&(uint64_t)st.st_size>NV_MAX_FILE) result=NV_TOO_LARGE;
    pthread_mutex_unlock(&vault.fs_lock);
    if(result!=NV_OK) { if(fd>=0)close(fd);return reply(s,NV_GET,result); }
    char metadata[128];snprintf(metadata,sizeof(metadata),"{\"size\":%llu}",(unsigned long long)st.st_size);
    if(!nv_send(s->socket,NV_GET|NV_RESPONSE,NV_OK,metadata,strlen(metadata))) { close(fd);return 0; }
    unsigned char buffer[NV_CHUNK];uint64_t sent=0;
    int ok=1;
    while(ok&&sent<(uint64_t)st.st_size) {
        size_t need=(uint64_t)st.st_size-sent>NV_CHUNK?NV_CHUNK:(size_t)((uint64_t)st.st_size-sent);
        ssize_t n=read(fd,buffer,need);
        if(n<0&&errno==EINTR) continue;
        if(n<=0) { ok=0;break; }
        ok=nv_send(s->socket,NV_DATA|NV_RESPONSE,NV_OK,buffer,(size_t)n);
        sent+=(uint64_t)n;
    }
    close(fd);
    if(!ok) { (void)reply(s,NV_END,NV_IO_ERROR);return 0; }
    snprintf(metadata,sizeof(metadata),"{\"size\":%llu}",(unsigned long long)sent);
    return nv_send(s->socket,NV_END|NV_RESPONSE,NV_OK,metadata,strlen(metadata));
}
static int file_operation(Session *s,unsigned op,Reader *r) {
    char path[NV_PATH],other[NV_PATH],leaf[256],target[256];int result;
    if(!path_argument(r,path)||!*path) return NV_FORBIDDEN;
    if(op==NV_RENAME&&(!path_argument(r,other)||!*other)) return NV_FORBIDDEN;
    if(!nv_done(r)) return NV_BAD_REQUEST;
    pthread_mutex_lock(&vault.fs_lock);
    int parent=vault_parent(s->root,path,leaf);
    if(parent<0) result=vault_error();
    else if(op==NV_MKDIR) result=mkdirat(parent,leaf,0700)==0?NV_OK:vault_error();
    else {
        struct stat st;
        if(fstatat(parent,leaf,&st,AT_SYMLINK_NOFOLLOW)<0) result=vault_error();
        else if(!S_ISREG(st.st_mode)&&!S_ISDIR(st.st_mode)) result=NV_FORBIDDEN;
        else if(op==NV_DELETE) result=unlinkat(parent,leaf,S_ISDIR(st.st_mode)?AT_REMOVEDIR:0)==0?NV_OK:vault_error();
        else {
            int destination=vault_parent(s->root,other,target);
            if(destination<0) result=vault_error();
            else {
                struct stat existing;
                if(fstatat(destination,target,&existing,AT_SYMLINK_NOFOLLOW)==0) result=NV_CONFLICT;
                else if(errno!=ENOENT) result=vault_error();
                else result=renameat(parent,leaf,destination,target)==0?NV_OK:vault_error();
                if(result==NV_OK) (void)fsync(destination);
                close(destination);
            }
        }
    }
    if(parent>=0) { if(result==NV_OK)(void)fsync(parent);close(parent); }
    pthread_mutex_unlock(&vault.fs_lock);return result;
}
static int dispatch(Session *s,Frame *f) {
    Reader r={f->data,(size_t)f->length,0};
    if(f->status||f->op&NV_RESPONSE) return reply(s,f->op,NV_BAD_REQUEST);
    if(s->upload_fd>=0) {
        if(f->op==NV_DATA) return reply(s,f->op,upload_data(s,f));
        if(f->op==NV_COMMIT&&!f->length) return reply(s,f->op,upload_commit(s));
        if(f->op==NV_ABORT&&!f->length) { upload_abort(s);return reply(s,f->op,NV_OK); }
        return reply(s,f->op,NV_BUSY);
    }
    if(f->op==NV_HELLO) {
        if(f->length) return reply(s,f->op,NV_BAD_REQUEST);
        const char *hello="{\"server\":\"NetVaultSimple\",\"protocol\":2,\"transport\":\"tcp\",\"max_file_bytes\":104857600}";
        return nv_send(s->socket,NV_HELLO|NV_RESPONSE,NV_OK,hello,strlen(hello));
    }
    if(f->op==NV_REGISTER||f->op==NV_LOGIN) {
        char user[NV_NAME],password[129];int result;
        if(s->root>=0) return reply(s,f->op,NV_CONFLICT);
        if(!nv_string(&r,user,sizeof(user))||!nv_string(&r,password,sizeof(password))||!nv_done(&r)) return reply(s,f->op,NV_BAD_REQUEST);
        if(f->op==NV_REGISTER) result=vault_register(&vault,user,password);
        else {
            result=vault_login(&vault,user,password,&s->user_id);
            if(result==NV_OK) {
                s->root=vault_user_root(&vault,s->user_id);
                if(s->root<0) result=NV_IO_ERROR;
                else { snprintf(s->username,sizeof(s->username),"%s",user);s->failures=0; }
            } else s->failures++;
        }
        OPENSSL_cleanse(password,sizeof(password));
        int ok=reply(s,f->op,result);
        return ok&&s->failures<5;
    }
    if(s->root<0) return reply(s,f->op,NV_UNAUTHORIZED);
    if(f->op==NV_LOGOUT) {
        if(f->length) return reply(s,f->op,NV_BAD_REQUEST);
        close(s->root);s->root=-1;s->user_id=0;s->username[0]=0;return reply(s,f->op,NV_OK);
    }
    if(f->op==NV_LIST) {
        char path[NV_PATH];Json j;json_init(&j);
        if(!path_argument(&r,path)) return reply(s,f->op,NV_FORBIDDEN);
        if(!nv_done(&r)) return reply(s,f->op,NV_BAD_REQUEST);
        pthread_mutex_lock(&vault.fs_lock);int result=vault_list(s->root,path,&j);pthread_mutex_unlock(&vault.fs_lock);
        int ok=result==NV_OK?nv_send(s->socket,f->op|NV_RESPONSE,NV_OK,j.data,j.size):reply(s,f->op,result);
        json_free(&j);return ok;
    }
    if(f->op==NV_MKDIR||f->op==NV_DELETE||f->op==NV_RENAME) return reply(s,f->op,file_operation(s,f->op,&r));
    if(f->op==NV_PUT) return reply(s,f->op,upload_begin(s,&r));
    if(f->op==NV_GET) return download_file(s,&r);
    if(f->op==NV_ABORT&&!f->length) return reply(s,f->op,NV_OK);
    return reply(s,f->op,NV_BAD_REQUEST);
}
static void *serve_client(void *argument) {
    Session *s=argument;
    struct timeval timeout={120,0};
    setsockopt(s->socket,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));
    setsockopt(s->socket,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
    Frame frame;
    while(running&&nv_receive(s->socket,&frame)) {
        int ok=dispatch(s,&frame);
        flockfile(stdout);
        printf("request op=%u user=%s bytes=%llu\n",frame.op,*s->username?s->username:"guest",(unsigned long long)frame.length);
        funlockfile(stdout);
        if(frame.op==NV_REGISTER||frame.op==NV_LOGIN) OPENSSL_cleanse(frame.data,(size_t)frame.length);
        nv_free_frame(&frame);if(!ok) break;
    }
    upload_abort(s);if(s->root>=0)close(s->root);
    pthread_mutex_lock(&slots_lock);
    close(s->socket);slots[s->slot]=-1;active_clients--;
    pthread_cond_broadcast(&slots_empty);pthread_mutex_unlock(&slots_lock);
    free(s);return NULL;
}
static void usage(const char *program) {
    printf("NetVault Simple - C TCP file server\nUsage: %s [--port 5550] [--bind 0.0.0.0] [--data data/simple]\n",program);
}
int main(int argc,char **argv) {
    const char *bind_address="0.0.0.0",*data_path="data/simple";int port=5550;
    for(int i=1;i<argc;i++) {
        if(!strcmp(argv[i],"--help")) { usage(argv[0]);return 0; }
        if(i+1>=argc) { usage(argv[0]);return 1; }
        const char *key=argv[i],*value=argv[++i];
        if(!strcmp(key,"--port")) {
            char *end;long p=strtol(value,&end,10);
            if(!*value||*end||p<1||p>65535) { fprintf(stderr,"Invalid port\n");return 1; }
            port=(int)p;
        } else if(!strcmp(key,"--bind"))bind_address=value;
        else if(!strcmp(key,"--data"))data_path=value;
        else { usage(argv[0]);return 1; }
    }
    umask(0077);setvbuf(stdout,NULL,_IOLBF,0);signal(SIGPIPE,SIG_IGN);
    struct sigaction action;memset(&action,0,sizeof(action));action.sa_handler=stop_signal;
    sigemptyset(&action.sa_mask);sigaction(SIGINT,&action,NULL);sigaction(SIGTERM,&action,NULL);
    if(!strcmp(data_path,"data/simple")&&mkdir("data",0700)<0&&errno!=EEXIST) { perror("data");return 1; }
    if(!vault_init(&vault,data_path)) {
        fprintf(stderr,"Cannot initialize private storage/database.\n");vault_close(&vault);return 1;
    }
    int listener=socket(AF_INET,SOCK_STREAM|SOCK_CLOEXEC,0),reuse=1;
    struct sockaddr_in address;memset(&address,0,sizeof(address));
    address.sin_family=AF_INET;address.sin_port=htons((uint16_t)port);
    if(listener<0||inet_pton(AF_INET,bind_address,&address.sin_addr)!=1) {
        fprintf(stderr,"Invalid IPv4 bind address/socket\n");if(listener>=0)close(listener);vault_close(&vault);return 1;
    }
    setsockopt(listener,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof(reuse));
    if(bind(listener,(struct sockaddr *)&address,sizeof(address))<0||listen(listener,64)<0) {
        perror("bind/listen");close(listener);vault_close(&vault);return 1;
    }
    for(int i=0;i<MAX_CLIENTS;i++)slots[i]=-1;
    printf("NetVault Simple | C TCP server | %s:%d\nStorage: %s | max file: 100 MiB\nREADY\n",bind_address,port,data_path);
    while(running) {
        struct pollfd event={listener,POLLIN,0};int ready=poll(&event,1,500);
        if(ready<0&&errno==EINTR)continue;
        if(ready<=0) { if(ready<0)break;continue; }
        int peer=accept4(listener,NULL,NULL,SOCK_CLOEXEC);if(peer<0)continue;
        setsockopt(peer,IPPROTO_TCP,TCP_NODELAY,&reuse,sizeof(reuse));
        pthread_mutex_lock(&slots_lock);int slot=-1;
        for(int i=0;i<MAX_CLIENTS;i++)if(slots[i]<0) { slot=i;break; }
        if(slot<0) { close(peer);pthread_mutex_unlock(&slots_lock);continue; }
        Session *session=calloc(1,sizeof(*session));
        if(!session) { close(peer);pthread_mutex_unlock(&slots_lock);continue; }
        session->socket=peer;session->slot=slot;session->root=-1;session->upload_fd=-1;
        slots[slot]=peer;active_clients++;
        pthread_t thread;
        if(pthread_create(&thread,NULL,serve_client,session)!=0) {
            active_clients--;slots[slot]=-1;close(peer);free(session);
        } else pthread_detach(thread);
        pthread_mutex_unlock(&slots_lock);
    }
    close(listener);pthread_mutex_lock(&slots_lock);
    for(int i=0;i<MAX_CLIENTS;i++)if(slots[i]>=0)shutdown(slots[i],SHUT_RDWR);
    while(active_clients)pthread_cond_wait(&slots_empty,&slots_lock);
    pthread_mutex_unlock(&slots_lock);vault_close(&vault);
    puts("Server stopped; partial uploads removed.");return 0;
}
