/* Host harness exercises the real firmware TLS stream against a loopback
 * TLS server. Host entropy and TCP are intentionally substitutes. */
#include "tls_stream.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <poll.h>
#include <assert.h>
#include "pico/stdlib.h"
int mbedtls_hardware_poll(void *data,unsigned char *out,size_t n,size_t *olen) {
    (void)data;
    FILE *f=fopen("/dev/urandom","rb");
    if(!f) return -1;
    *olen=fread(out,1,n,f); fclose(f);
    return *olen==n?0:-1;
}
static int send_cb(void *ctx,const unsigned char *b,size_t n) {
    int fd=*(int*)ctx;
    if(n>1024) n=1024;
    ssize_t r=send(fd,b,n,0);
    return r<0?(errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR?-1:-2):(int)r;
}
static int recv_cb(void *ctx,unsigned char *b,size_t n) {
    int fd=*(int*)ctx;
    if(n>317) n=317;
    ssize_t r=recv(fd,b,n,0);
    return r<0?(errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR?-1:-2):(int)r;
}
static void pause_ms(void) { struct timespec ts={0,1000000}; nanosleep(&ts,NULL); }
int main(int argc,char **argv) {
    if(argc!=5) return 2;
    const char *host=argv[1],*mode=argv[4];
    uint64_t clock=strtoull(argv[3],NULL,10);
    if(!strcmp(mode,"no-clock")) {
        if(tls_start(host,send_cb,recv_cb,NULL)) return 1;
        puts("PASS no clock rejected"); return 0;
    }
    if(!tls_set_clock(clock)) return 2;
    if(!strcmp(mode,"roots")) {
        if(!tls_start(host,send_cb,recv_cb,NULL)) {
            fprintf(stderr,"Bundled root setup failed: %d\n",tls_last_error()); return 2;
        }
        tls_reset(); puts("PASS bundled trust anchor parsing and TLS setup"); return 0;
    }
    bool public_test=!strcmp(mode,"public");
    struct addrinfo hints={0},*addresses=NULL;
    hints.ai_family=AF_INET; hints.ai_socktype=SOCK_STREAM;
    if(getaddrinfo(public_test?host:"127.0.0.1",argv[2],&hints,&addresses)) return 2;
    int fd=-1;
    for(struct addrinfo *a=addresses;a;a=a->ai_next) {
        fd=socket(a->ai_family,a->ai_socktype,a->ai_protocol);
        if(fd<0) continue;
        if(!connect(fd,a->ai_addr,a->ai_addrlen)) break;
        close(fd); fd=-1;
    }
    freeaddrinfo(addresses);
    if(fd<0) return 2;
    fcntl(fd,F_SETFL,fcntl(fd,F_GETFL,0)|O_NONBLOCK);
    if(!tls_start(host,send_cb,recv_cb,&fd)) {
        fprintf(stderr,"TLS setup error %d\n",tls_last_error()); return 2;
    }
    int r=0; uint64_t deadline=time_us_64()+5000000u;
    while(!r&&time_us_64()<deadline) { r=tls_handshake(); if(!r) pause_ms(); }
    if(public_test) {
        if(r!=1) { fprintf(stderr,"Public handshake failed err=%d flags=%x\n",tls_last_error(),tls_verify_flags()); return 1; }
        char request[128];
        int n=snprintf(request,sizeof request,"GET / HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n",host);
        if(n<=0 || (size_t)n>=sizeof request) return 2;
        r=0; deadline=time_us_64()+5000000u;
        while(!r&&time_us_64()<deadline) { r=tls_write((const uint8_t*)request,(size_t)n); if(!r) pause_ms(); }
        if(r!=n) return 1;
        uint8_t prefix[5]; size_t count=0; deadline=time_us_64()+5000000u;
        while(count<sizeof prefix&&time_us_64()<deadline) {
            r=tls_read(prefix+count,sizeof prefix-count);
            if(r==-2) { pause_ms(); continue; }
            if(r<=0) return 1;
            count+=(size_t)r;
        }
        if(count!=sizeof prefix||memcmp(prefix,"HTTP/",sizeof prefix)) return 1;
        printf("PASS public TLS 1.2 hostname/chain verified and encrypted HTTP response: %s\n",host);
        tls_reset(); close(fd); return 0;
    }
    if(strcmp(mode,"ok")) {
        if(r!=-1 || !tls_verify_flags()) {
            fprintf(stderr,"FAIL expected cert verification rejection r=%d flags=%x err=%d\n",r,tls_verify_flags(),tls_last_error()); return 1;
        }
        printf("PASS %s rejected flags=%x\n",mode,tls_verify_flags());
        tls_reset(); close(fd); return 0;
    }
    if(r!=1) { fprintf(stderr,"Handshake failed r=%d flags=%x err=%d\n",r,tls_verify_flags(),tls_last_error()); return 1; }
    const uint8_t msg[]="GET / HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n";
    r=0; deadline=time_us_64()+5000000u;
    while(!r&&time_us_64()<deadline) { r=tls_write(msg,sizeof msg-1); if(!r) pause_ms(); }
    if(r!=(int)sizeof msg-1) return 1;
    uint8_t buf[256]; unsigned count=0; deadline=time_us_64()+5000000u;
    while(time_us_64()<deadline&&count<sizeof buf) {
        r=tls_read(buf+count,sizeof buf-count);
        if(r==-2) { pause_ms(); continue; }
        if(r<0) { fprintf(stderr,"TLS read failed %d\n",tls_last_error()); return 1; }
        if(!r) break;
        count+=(unsigned)r;
    }
    const char expected[]="HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nOK";
    if(r!=0||count!=sizeof expected-1||memcmp(buf,expected,count)) return 1;
    puts("PASS TLS handshake, encrypted HTTP, authenticated EOF");
    tls_reset(); close(fd); return 0;
}
