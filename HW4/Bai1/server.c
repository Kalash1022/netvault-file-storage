/* IT4062 HW4 Bai 1 - Le Quang Loi 20235767 */
#include "../common.h"
#define MAX_TEXT 4095
static void handle(socket_t fd) {
    unsigned long len; char input[MAX_TEXT+1],letters[MAX_TEXT+1],digits[MAX_TEXT+1];
    size_t i,l=0,d=0; int valid=1; char response[2*MAX_TEXT+32]; size_t out;
    if(!recv_u32(fd,&len) || len>MAX_TEXT || !recv_all(fd,input,(size_t)len)) return;
    input[len]=0;
    for(i=0;i<(size_t)len;i++) {
        unsigned char ch=(unsigned char)input[i];
        if(ch>='0' && ch<='9') digits[d++]=(char)ch;
        else if((ch>='A'&&ch<='Z') || (ch>='a'&&ch<='z')) letters[l++]=(char)ch;
        else { valid=0; break; }
    }
    digits[d]=0; letters[l]=0;
    if(!valid) strcpy(response,"Error");
    else {
        /* Explicit two-field format also represents an empty field. */
        sprintf(response,"%s\n%s",digits,letters);
    }
    out=strlen(response);
    send_u32(fd,(unsigned long)out);
    send_all(fd,response,out);
    printf("Input: %s | Output: %s\n",input,valid?"split OK":"Error");
    fflush(stdout);
}
int main(int argc,char **argv) {
    unsigned short port; socket_t server,peer;
    if(argc!=2 || !port_value(argv[1],&port)) {
        fprintf(stderr,"Usage: %s PortNumber\n",argv[0]); return 1;
    }
    if(!net_init()) return 1;
    server=listen_on(port);
    if(server==INVALID_SOCKET) { net_error("listen"); net_done(); return 1; }
    printf("Le Quang Loi - 20235767 | Bai 1 TCP server | port %u\n",port);
    fflush(stdout);
    for(;;) {
        peer=accept(server,NULL,NULL);
        if(peer==INVALID_SOCKET) { net_error("accept"); continue; }
        handle(peer); CLOSESOCKET(peer);
    }
}
