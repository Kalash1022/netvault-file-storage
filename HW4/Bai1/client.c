/* IT4062 HW4 Bai 1 - Le Quang Loi 20235767 */
#include "../common.h"
#define MAX_TEXT 4095
int main(int argc,char **argv) {
    unsigned short port; char input[MAX_TEXT+1],response[2*MAX_TEXT+32];
    socket_t fd; int r; unsigned long len;
    if(argc!=3 || !port_value(argv[2],&port)) {
        fprintf(stderr,"Usage: %s IPAddress PortNumber\n",argv[0]); return 1;
    }
    { struct in_addr ip; if(!ip_value(argv[1],&ip)) {
        fprintf(stderr,"Invalid IP address\n"); return 1;
    }}
    if(!net_init()) return 1;
    puts("Le Quang Loi - 20235767 | Bai 1 TCP client");
    for(;;) {
        printf("Input string (empty to exit): "); fflush(stdout);
        r=input_line(input,sizeof(input));
        if(r==0 || (r==1 && !input[0])) break;
        if(r<0) { puts("Input too long"); continue; }
        fd=connect_to(argv[1],port);
        if(fd==INVALID_SOCKET) { net_error("connect"); net_done(); return 1; }
        len=(unsigned long)strlen(input);
        if(!send_u32(fd,len) || !send_all(fd,input,len) ||
           !recv_u32(fd,&len) || len>=sizeof(response) ||
           !recv_all(fd,response,(size_t)len)) {
            puts("Error: connection interrupted"); CLOSESOCKET(fd); net_done(); return 1;
        }
        response[len]=0;
        if(strcmp(response,"Error")==0) puts("Error");
        else {
            char *sep=strchr(response,'\n');
            if(!sep) puts("Error: invalid response");
            else {
                *sep=0;
                if(response[0]) puts(response);
                if(sep[1]) puts(sep+1);
            }
        }
        CLOSESOCKET(fd);
    }
    net_done(); return 0;
}
