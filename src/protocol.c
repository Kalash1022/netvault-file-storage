#include "protocol.h"
#include <errno.h>
#include <sys/socket.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int nv_read(int fd, void *data, size_t count) {
    unsigned char *p=data;
    while(count) {
        ssize_t n=recv(fd,p,count,0);
        if(n<0 && errno==EINTR) continue;
        if(n<=0) return 0;
        p+=n; count-=(size_t)n;
    }
    return 1;
}
int nv_write(int fd, const void *data, size_t count) {
    const unsigned char *p=data;
    while(count) {
        ssize_t n=send(fd,p,count,MSG_NOSIGNAL);
        if(n<0 && errno==EINTR) continue;
        if(n<=0) return 0;
        p+=n; count-=(size_t)n;
    }
    return 1;
}
int nv_receive(int fd, Frame *f) {
    unsigned char header[16];
    memset(f,0,sizeof(*f));
    if(!nv_read(fd,header,sizeof(header)) || memcmp(header,"NVP2",4)) return 0;
    f->op=(uint16_t)((header[4]<<8)|header[5]);
    f->status=(uint16_t)((header[6]<<8)|header[7]);
    for(int i=8;i<16;i++) f->length=(f->length<<8)|header[i];
    if(f->length>NV_FRAME_LIMIT) return 0;
    f->data=malloc((size_t)f->length+1);
    if(!f->data) return 0;
    if(f->length && !nv_read(fd,f->data,(size_t)f->length)) { nv_free_frame(f); return 0; }
    f->data[f->length]=0;
    return 1;
}
void nv_free_frame(Frame *f) { free(f->data); f->data=NULL; }
int nv_send(int fd,uint16_t op,uint16_t status,const void *data,size_t count) {
    unsigned char h[16]={'N','V','P','2',0}; uint64_t length=count;
    h[4]=(unsigned char)(op>>8); h[5]=(unsigned char)op;
    h[6]=(unsigned char)(status>>8); h[7]=(unsigned char)status;
    for(int i=15;i>=8;i--) { h[i]=(unsigned char)length; length>>=8; }
    return nv_write(fd,h,sizeof(h)) && (!count || nv_write(fd,data,count));
}
int nv_reply(int fd,uint16_t op,uint16_t status,const char *message) {
    Json j; json_init(&j); json_add(&j,"{\"message\":"); json_string(&j,message); json_add(&j,"}");
    int ok=!j.failed && nv_send(fd,(uint16_t)(op|NV_RESPONSE),status,j.data,j.size);
    json_free(&j); return ok;
}
int nv_bytes(Reader *r,void *out,size_t n) {
    if(r->offset>r->size || n>r->size-r->offset) return 0;
    memcpy(out,r->data+r->offset,n); r->offset+=n; return 1;
}
int nv_u64(Reader *r,uint64_t *v) {
    unsigned char b[8]; if(!nv_bytes(r,b,8)) return 0;
    *v=0; for(int i=0;i<8;i++) *v=(*v<<8)|b[i]; return 1;
}
int nv_utf8(const unsigned char *s,size_t n) {
    size_t i=0;
    while(i<n) {
        unsigned c=s[i++]; unsigned cp; int extra;
        if(c<0x80) { if(c==0) return 0; continue; }
        if(c>=0xc2 && c<=0xdf) { cp=c&31; extra=1; }
        else if(c>=0xe0 && c<=0xef) { cp=c&15; extra=2; }
        else if(c>=0xf0 && c<=0xf4) { cp=c&7; extra=3; }
        else return 0;
        if(i+(size_t)extra>n) return 0;
        for(int k=0;k<extra;k++) { c=s[i++]; if((c&0xc0)!=0x80) return 0; cp=(cp<<6)|(c&63); }
        if((extra==1 && cp<0x80)||(extra==2 && cp<0x800)||(extra==3 && cp<0x10000) ||
           cp>0x10ffff || (cp>=0xd800 && cp<=0xdfff)) return 0;
    }
    return 1;
}
int nv_string(Reader *r,char *out,size_t cap) {
    unsigned char b[4]; uint32_t n;
    if(!nv_bytes(r,b,4)) return 0;
    n=((uint32_t)b[0]<<24)|((uint32_t)b[1]<<16)|((uint32_t)b[2]<<8)|b[3];
    if(n>=cap || n>r->size-r->offset || !nv_utf8(r->data+r->offset,n)) return 0;
    memcpy(out,r->data+r->offset,n); out[n]=0; r->offset+=n; return 1;
}
int nv_done(Reader *r) { return r->offset==r->size; }
void json_init(Json *j) { memset(j,0,sizeof(*j)); }
void json_add(Json *j,const char *text) {
    size_t n=strlen(text);
    if(j->failed) return;
    if(n>NV_FRAME_LIMIT-j->size) { j->failed=1; return; }
    if(j->size+n+1>j->capacity) {
        size_t cap=(j->size+n+1)*2; char *p=realloc(j->data,cap);
        if(!p) { j->failed=1; return; } j->data=p; j->capacity=cap;
    }
    memcpy(j->data+j->size,text,n+1); j->size+=n;
}
void json_format(Json *j,const char *fmt,...) {
    char buffer[128]; va_list args;
    va_start(args,fmt); int n=vsnprintf(buffer,sizeof(buffer),fmt,args); va_end(args);
    if(n<0 || (size_t)n>=sizeof(buffer)) j->failed=1; else json_add(j,buffer);
}
void json_string(Json *j,const char *s) {
    json_add(j,"\"");
    for(const unsigned char *p=(const unsigned char *)s;*p;p++) {
        char text[8];
        if(*p=='"' || *p=='\\') { text[0]='\\';text[1]=(char)*p;text[2]=0; }
        else if(*p<32) snprintf(text,sizeof(text),"\\u%04x",*p);
        else { text[0]=(char)*p;text[1]=0; }
        json_add(j,text);
    }
    json_add(j,"\"");
}
void json_free(Json *j) { free(j->data); memset(j,0,sizeof(*j)); }
