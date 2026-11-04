/* IT4062 HW4 Bai 2 - Le Quang Loi 20235767 */
#include "../common.h"
#define CHUNK 16384
#define MAX_FILE (100ULL*1024ULL*1024ULL)
static int safe_name(const char *s) {
    size_t i,n=strlen(s);
    if(n==0 || n>255 || strcmp(s,".")==0 || strcmp(s,"..")==0) return 0;
    for(i=0;i<n;i++) {
        unsigned char c=(unsigned char)s[i];
        if(c<32 || strchr("/\\:<>\"|?*",c)) return 0;
    }
    return 1;
}
static int ensure_upload_dir(void) {
#ifdef _WIN32
    if(_mkdir("uploads")==0 || errno==EEXIST) return 1;
#else
    if(mkdir("uploads",0755)==0 || errno==EEXIST) return 1;
#endif
    perror("uploads directory"); return 0;
}
static void handle(socket_t peer) {
    unsigned long namelen; unsigned long long remaining,size;
    char name[256],path[300],buffer[CHUNK]; FILE *file; int got,ok;
    struct stat existing;
    unsigned char answer;
    if(!recv_u32(peer,&namelen) || namelen==0 || namelen>255 ||
       !recv_all(peer,name,(size_t)namelen) || !recv_u64(peer,&size)) return;
    name[namelen]=0;
    if(!safe_name(name) || size>MAX_FILE) {
        answer=3; send_all(peer,&answer,1); return;
    }
    sprintf(path,"uploads/%s",name);
    if(stat(path,&existing)==0) { answer=2; send_all(peer,&answer,1);
        printf("Duplicate: %s\n",name); fflush(stdout); return; }
    file=fopen(path,"wb");
    if(!file) { answer=3; send_all(peer,&answer,1); return; }
    answer=1;
    if(!send_all(peer,&answer,1)) { fclose(file); remove(path); return; }
    remaining=size; ok=1;
    while(remaining) {
        int want=(int)(remaining>CHUNK?CHUNK:remaining);
        got=recv(peer,buffer,want,0);
        if(got<=0 || fwrite(buffer,1,(size_t)got,file)!=(size_t)got) {
            ok=0; break;
        }
        remaining-=(unsigned long long)got;
    }
    if(fclose(file)!=0) ok=0;
    if(!ok) {
        remove(path); answer=4;
        printf("Interrupted: %s\n",name);
    } else {
        answer=0;
        printf("Saved: %s (%llu bytes)\n",name,size);
    }
    fflush(stdout);
    send_all(peer,&answer,1);
}
int main(int argc,char **argv) {
    unsigned short port; socket_t server,peer;
    if(argc!=2 || !port_value(argv[1],&port)) {
        fprintf(stderr,"Usage: %s PortNumber\n",argv[0]); return 1;
    }
    if(!ensure_upload_dir() || !net_init()) return 1;
    server=listen_on(port);
    if(server==INVALID_SOCKET) { net_error("listen"); net_done(); return 1; }
    printf("Le Quang Loi - 20235767 | Bai 2 TCP file server | port %u\n",port);
    fflush(stdout);
    for(;;) {
        peer=accept(server,NULL,NULL);
        if(peer==INVALID_SOCKET) { net_error("accept"); continue; }
        handle(peer); CLOSESOCKET(peer);
    }
}
