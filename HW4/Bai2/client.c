/* IT4062 HW4 Bai 2 - Le Quang Loi 20235767 */
#include "../common.h"
#define CHUNK 16384
#define MAX_FILE (100ULL*1024ULL*1024ULL)
static const char *basename_of(const char *path) {
    const char *p=path,*base=path;
    for(;*p;p++) if(*p=='/' || *p=='\\') base=p+1;
    return base;
}
static void transfer(const char *ip,unsigned short port,const char *path) {
    const char *name=basename_of(path);
    FILE *file; socket_t peer; long length; unsigned long long left;
    unsigned char status; char buffer[CHUNK]; size_t amount;
    if(!*name || strlen(name)>255) { puts("Error: Invalid file name"); return; }
    file=fopen(path,"rb");
    if(!file) { puts("Error: File not found"); return; }
    if(fseek(file,0,SEEK_END)!=0 || (length=ftell(file))<0 ||
       fseek(file,0,SEEK_SET)!=0 || (unsigned long long)length>MAX_FILE) {
        puts("Error: File is too large or unreadable"); fclose(file); return;
    }
    peer=connect_to(ip,port);
    if(peer==INVALID_SOCKET) { net_error("connect"); fclose(file); return; }
    if(!send_u32(peer,(unsigned long)strlen(name)) ||
       !send_all(peer,name,strlen(name)) ||
       !send_u64(peer,(unsigned long long)length) ||
       !recv_all(peer,&status,1)) {
        puts("Error: File tranfering is interupted"); goto done;
    }
    if(status==2) { puts("Error: File is existent on server"); goto done; }
    if(status!=1) { puts("Error: Server rejected file"); goto done; }
    left=(unsigned long long)length;
    while(left) {
        amount=(size_t)(left>CHUNK?CHUNK:left);
        if(fread(buffer,1,amount,file)!=amount ||
           !send_all(peer,buffer,amount)) {
            puts("Error: File tranfering is interupted"); goto done;
        }
        left-=(unsigned long long)amount;
    }
    if(!recv_all(peer,&status,1) || status!=0)
        puts("Error: File tranfering is interupted");
    else puts("Successful transfering");
done:
    CLOSESOCKET(peer); fclose(file);
}
int main(int argc,char **argv) {
    unsigned short port; struct in_addr address; char path[4096]; int r;
    if(argc!=3 || !port_value(argv[2],&port)) {
        fprintf(stderr,"Usage: %s IPAddress PortNumber\n",argv[0]); return 1;
    }
    if(!ip_value(argv[1],&address)) { fputs("Invalid IP address\n",stderr); return 1; }
    if(!net_init()) return 1;
    puts("Le Quang Loi - 20235767 | Bai 2 TCP file client");
    for(;;) {
        printf("File path (empty to exit): "); fflush(stdout);
        r=input_line(path,sizeof(path));
        if(r==0 || (r==1 && !path[0])) break;
        if(r<0) { puts("Error: Path too long"); continue; }
        transfer(argv[1],port,path);
    }
    net_done(); return 0;
}
