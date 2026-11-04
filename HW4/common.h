#ifndef HW4_COMMON_H
#define HW4_COMMON_H
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <winsock2.h>
#include <direct.h>
typedef SOCKET socket_t;
#define CLOSESOCKET closesocket
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int socket_t;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define CLOSESOCKET close
#endif

static inline int net_init(void) {
#ifdef _WIN32
    WSADATA w;
    if (WSAStartup(MAKEWORD(2,2), &w)) return 0;
#endif
    return 1;
}
static inline void net_done(void) {
#ifdef _WIN32
    WSACleanup();
#endif
}
static inline void net_error(const char *where) {
#ifdef _WIN32
    fprintf(stderr,"%s: Winsock error %d\n",where,WSAGetLastError());
#else
    perror(where);
#endif
}
static inline int port_value(const char *s, unsigned short *out) {
    char *end; long n;
    errno=0; n=strtol(s,&end,10);
    if(errno || !*s || *end || n<1 || n>65535) return 0;
    *out=(unsigned short)n; return 1;
}
static inline int ip_value(const char *s, struct in_addr *out) {
    unsigned int b[4]; char tail;
    unsigned char raw[4]; int i;
    if(sscanf(s,"%u.%u.%u.%u%c",&b[0],&b[1],&b[2],&b[3],&tail)!=4) return 0;
    for(i=0;i<4;i++) { if(b[i]>255) return 0; raw[i]=(unsigned char)b[i]; }
    memcpy(&out->s_addr,raw,4); return 1;
}
static inline socket_t listen_on(unsigned short port) {
    socket_t fd; struct sockaddr_in a;
    fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(fd==INVALID_SOCKET) return INVALID_SOCKET;
    memset(&a,0,sizeof(a)); a.sin_family=AF_INET;
    a.sin_addr.s_addr=htonl(INADDR_ANY); a.sin_port=htons(port);
    if(bind(fd,(struct sockaddr *)&a,sizeof(a))==SOCKET_ERROR ||
       listen(fd,8)==SOCKET_ERROR) { CLOSESOCKET(fd); return INVALID_SOCKET; }
    return fd;
}
static inline socket_t connect_to(const char *ip, unsigned short port) {
    socket_t fd; struct sockaddr_in a;
    memset(&a,0,sizeof(a)); a.sin_family=AF_INET; a.sin_port=htons(port);
    if(!ip_value(ip,&a.sin_addr)) return INVALID_SOCKET;
    fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(fd==INVALID_SOCKET) return INVALID_SOCKET;
    if(connect(fd,(struct sockaddr *)&a,sizeof(a))==SOCKET_ERROR) {
        CLOSESOCKET(fd); return INVALID_SOCKET;
    }
    return fd;
}
/* TCP may send or receive fewer bytes than requested. Loop until exact count. */
static inline int send_all(socket_t fd,const void *data,size_t size) {
    const char *p=(const char *)data; int n;
    while(size) {
        n=send(fd,p,(int)(size>16384?16384:size),0);
        if(n<=0) return 0;
        p+=n; size-=(size_t)n;
    }
    return 1;
}
static inline int recv_all(socket_t fd,void *data,size_t size) {
    char *p=(char *)data; int n;
    while(size) {
        n=recv(fd,p,(int)(size>16384?16384:size),0);
        if(n<=0) return 0;
        p+=n; size-=(size_t)n;
    }
    return 1;
}
static inline int send_u32(socket_t fd,unsigned long n) {
    unsigned char b[4]; int i;
    for(i=3;i>=0;i--) { b[i]=(unsigned char)(n&255UL); n>>=8; }
    return send_all(fd,b,4);
}
static inline int recv_u32(socket_t fd,unsigned long *n) {
    unsigned char b[4]; int i;
    if(!recv_all(fd,b,4)) return 0;
    *n=0; for(i=0;i<4;i++) *n=(*n<<8)|b[i];
    return 1;
}
static inline int send_u64(socket_t fd,unsigned long long n) {
    unsigned char b[8]; int i;
    for(i=7;i>=0;i--) { b[i]=(unsigned char)(n&255ULL); n>>=8; }
    return send_all(fd,b,8);
}
static inline int recv_u64(socket_t fd,unsigned long long *n) {
    unsigned char b[8]; int i;
    if(!recv_all(fd,b,8)) return 0;
    *n=0; for(i=0;i<8;i++) *n=(*n<<8)|b[i];
    return 1;
}
static inline int input_line(char *buf,size_t cap) {
    size_t len; int ch;
    if(!fgets(buf,(int)cap,stdin)) return 0;
    len=strlen(buf);
    if(len && buf[len-1]=='\n') buf[--len]=0;
    else {
        ch=fgetc(stdin);
        if(ch!='\n' && ch!=EOF) {
            while((ch=fgetc(stdin))!='\n' && ch!=EOF) { }
            return -1;
        }
    }
    if(len && buf[len-1]=='\r') buf[len-1]=0;
    return 1;
}
#endif
