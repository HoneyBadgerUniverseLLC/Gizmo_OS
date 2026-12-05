/* Experimental outbound TCP. One poll context, no server, no automatic
 * connection, no credentials persisted. Backpressure via TCP window. */
#include "net_client.h"
#include "net_client_protocol.h"
#include "storage_service.h"
#include <pico/cyw43_arch.h>
#include <pico/stdlib.h>
#include <lwip/tcp.h>
#include <lwip/dns.h>
#include <lwip/netif.h>
#include <stdio.h>
#include <string.h>
#ifdef GIZMO_NET_TLS
#include "tls_stream.h"
static bool secure,secure_ready;
static int secure_error;
static uint32_t secure_flags;
#endif
typedef enum { W_OFF,W_JOINING,W_UP,W_FAILED } wifi_t;
typedef enum { T_IDLE,T_DNS,T_CONNECTING,T_UP,T_EOF,T_FAILED } tcp_t;
static wifi_t wifi;
static tcp_t state;
static bool initialized;
static uint32_t wifi_start,tcp_start,epoch,last_poll;
static uint16_t port;
static struct tcp_pcb *pcb;
#define RX_CAP 2048u
static uint8_t rx[RX_CAP];
static unsigned head,count;
static uint32_t ms(void) { return to_ms_since_boot(get_absolute_time()); }
static void stop(tcp_t next,bool discard) {
    ++epoch;
#ifdef GIZMO_NET_TLS
    if(secure) { discard=true; if(next==T_FAILED && !secure_error) secure_error=-1; }
    tls_reset(); secure=secure_ready=false;
#endif
    if(pcb) {
        struct tcp_pcb *p=pcb; pcb=NULL;
        tcp_arg(p,NULL); tcp_recv(p,NULL); tcp_err(p,NULL); tcp_abort(p);
    }
    state=next;
    if(discard) head=count=0;
}
static void failed(void *arg,err_t err) {
    (void)arg; (void)err; pcb=NULL; state=T_FAILED;
}
static err_t received(void *arg,struct tcp_pcb *p,struct pbuf *b,err_t err) {
    (void)arg;
    if(p!=pcb) { if(b) pbuf_free(b); return ERR_OK; }
    if(err!=ERR_OK) { if(b) pbuf_free(b); stop(T_FAILED,false); return ERR_ABRT; }
    if(!b) { state=T_EOF; return ERR_OK; }
    if(b->tot_len>RX_CAP-count) return ERR_MEM;
    for(unsigned i=0;i<b->tot_len;i++) rx[(head+count+i)%RX_CAP]=pbuf_get_at(b,(u16_t)i);
    count+=b->tot_len; pbuf_free(b); return ERR_OK;
}
static err_t connected(void *arg,struct tcp_pcb *p,err_t err) {
    (void)arg;
    if(p!=pcb || err!=ERR_OK) { stop(T_FAILED,false); return ERR_ABRT; }
    state=T_UP; return ERR_OK;
}
static bool open_tcp(const ip_addr_t *ip) {
    if(!IP_IS_V4(ip) || ip_addr_isany(ip)) return false;
    pcb=tcp_new_ip_type(IPADDR_TYPE_V4);
    if(!pcb) return false;
    tcp_err(pcb,failed); tcp_recv(pcb,received); state=T_CONNECTING;
    if(tcp_connect(pcb,ip,port,connected)!=ERR_OK) { stop(T_FAILED,true); return false; }
    return true;
}
static void dns_done(const char *name,const ip_addr_t *ip,void *arg) {
    (void)name;
    if(state!=T_DNS || (uint32_t)(uintptr_t)arg!=epoch) return;
    if(!ip || !open_tcp(ip)) stop(T_FAILED,true);
}
#ifdef GIZMO_NET_TLS
static int tls_tx(void *ctx,const unsigned char *b,size_t n) {
    (void)ctx;
    if(state!=T_UP || !pcb) return -2;
    size_t avail=tcp_sndbuf(pcb);
    if(n>avail) n=avail;
    if(n>1024) n=1024;
    if(!n) return -1;
    err_t e=tcp_write(pcb,b,(u16_t)n,TCP_WRITE_FLAG_COPY);
    if(e==ERR_MEM) return -1;
    if(e!=ERR_OK) return -2;
    tcp_output(pcb); return (int)n;
}
static int tls_rx(void *ctx,unsigned char *b,size_t n) {
    (void)ctx;
    if(n>count) n=count;
    if(!n) return state==T_EOF?0:state==T_FAILED?-2:-1;
    for(size_t i=0;i<n;i++) b[i]=rx[(head+i)%RX_CAP];
    head=(head+n)%RX_CAP; count-=n;
    if(pcb) tcp_recved(pcb,(u16_t)n);
    return (int)n;
}
static uint8_t tls_failure(void) {
    secure_error=tls_last_error(); secure_flags=tls_verify_flags();
    stop(T_FAILED,true); return NC_TLS_FAILED;
}
#endif
void net_client_poll(void) {
    if(!initialized) return;
    uint32_t now=ms();
    if(now-last_poll<2) return;
    last_poll=now; cyw43_arch_poll();
    int link=cyw43_tcpip_link_status(&cyw43_state,CYW43_ITF_STA);
    if(wifi==W_JOINING) {
        if(link==CYW43_LINK_UP) wifi=W_UP;
        else if(link<0 || now-wifi_start>=20000u) {
            cyw43_wifi_leave(&cyw43_state,CYW43_ITF_STA); wifi=W_FAILED;
        }
    } else if(wifi==W_UP && link!=CYW43_LINK_UP) {
        stop(T_FAILED,false); wifi=W_FAILED;
    }
    if((state==T_DNS || state==T_CONNECTING) && now-tcp_start>=15000u) stop(T_FAILED,true);
#ifdef GIZMO_NET_TLS
    if(secure && !secure_ready) {
        if(state==T_UP) {
            int r=tls_handshake();
            if(r==1) secure_ready=true;
            else if(r<0 || now-tcp_start>=60000u) tls_failure();
        } else if(state==T_EOF || state==T_FAILED) tls_failure();
    }
#endif
}
uint8_t net_client_service(uint8_t *ram,uint8_t cmd) {
    uint8_t *q=ram+STORAGE_REQ_ADDR,*r=ram+STORAGE_RESP_ADDR;
    r[0]=0;
#ifdef GIZMO_NET_TLS
    if(cmd==NC_CLOCK) {
        if(q[0]!=10) return STORAGE_BAD_REQUEST;
        uint64_t epoch_seconds=0;
        for(unsigned i=1;i<=10;i++) {
            if(q[i]<'0'||q[i]>'9') return STORAGE_BAD_REQUEST;
            epoch_seconds=epoch_seconds*10+q[i]-'0';
        }
        return tls_set_clock(epoch_seconds)?0:STORAGE_BAD_REQUEST;
    }
#endif
    if(cmd==NC_STATUS) {
        static const char *const w[]={"off","joining","up","failed"};
        static const char *const t[]={"idle","DNS","connecting","connected","EOF","failed"};
        const char *ip="0.0.0.0";
        char addr[16];
        if(wifi==W_UP && netif_default) { ip4addr_ntoa_r(netif_ip4_addr(netif_default),addr,sizeof addr); ip=addr; }
#ifdef GIZMO_NET_TLS
        int n=snprintf((char*)r+1,255,"Wi-Fi %s %s; TCP %s; TLS %s err %d flags %lx\r\n",w[wifi],ip,t[state],secure?(secure_ready?"verified":"handshake"):"off",secure_error,(unsigned long)secure_flags);
#else
        int n=snprintf((char*)r+1,255,"Wi-Fi %s %s; TCP %s\r\n",w[wifi],ip,t[state]);
#endif
        if(n<0 || n>=255) return STORAGE_IO;
        r[0]=(uint8_t)n; return 0;
    }
    if(cmd==NC_JOIN) {
        nc_credentials_t c;
        if(!nc_take_credentials(q,&c)) return STORAGE_BAD_REQUEST;
        if(wifi==W_JOINING || wifi==W_UP) { nc_wipe(&c,sizeof c); return NC_FAILED; }
        if(!initialized) {
            if(cyw43_arch_init()!=0) { nc_wipe(&c,sizeof c); wifi=W_FAILED; return NC_FAILED; }
            initialized=true; cyw43_arch_enable_sta_mode();
        }
        stop(T_IDLE,true);
        int rc=cyw43_arch_wifi_connect_async(c.ssid,c.password,CYW43_AUTH_WPA2_AES_PSK);
        nc_wipe(&c,sizeof c);
        if(rc) { wifi=W_FAILED; return NC_FAILED; }
        wifi_start=ms(); wifi=W_JOINING; return 0;
    }
    if(cmd==NC_LEAVE) {
        stop(T_IDLE,true);
        if(initialized) cyw43_wifi_leave(&cyw43_state,CYW43_ITF_STA);
        wifi=W_OFF; return 0;
    }
    if(cmd==NC_CLOSE) { stop(T_IDLE,true); return 0; }
    if(cmd==NC_CONNECTED) {
#ifdef GIZMO_NET_TLS
        if(secure && !secure_ready) return NC_PENDING;
        if(secure && secure_ready && (state==T_UP || state==T_EOF)) return 0;
        if(secure && state==T_FAILED) return tls_failure();
        if(state==T_FAILED && (secure_error || secure_flags)) return NC_TLS_FAILED;
#endif
        if(state==T_UP) return 0;
        if(state==T_DNS||state==T_CONNECTING) return NC_PENDING;
        return state==T_EOF?NC_EOF:NC_FAILED;
    }
    if(cmd==NC_RECV) {
#ifdef GIZMO_NET_TLS
        if(state==T_FAILED && (secure_error || secure_flags)) return NC_TLS_FAILED;
        if(secure) {
            if(!secure_ready) return NC_AGAIN;
            int n=tls_read(r+1,NC_CHUNK);
            if(n==-2) return NC_AGAIN;
            if(n<0) return tls_failure();
            if(!n) { stop(T_EOF,true); return NC_EOF; }
            r[0]=(uint8_t)n; return 0;
        }
#endif
        unsigned n=count<NC_CHUNK?count:NC_CHUNK;
        if(n) {
            for(unsigned i=0;i<n;i++) r[1+i]=rx[(head+i)%RX_CAP];
            head=(head+n)%RX_CAP; count-=n; r[0]=(uint8_t)n;
            if(pcb) tcp_recved(pcb,(u16_t)n);
            return 0;
        }
        if(state==T_EOF) return NC_EOF;
        if(state==T_UP||state==T_DNS||state==T_CONNECTING) return NC_AGAIN;
        return NC_FAILED;
    }
    if(wifi!=W_UP) return NC_OFFLINE;
    if(cmd==NC_CONNECT
#ifdef GIZMO_NET_TLS
        || cmd==NC_TLS_CONNECT
#endif
    ) {
        nc_endpoint_t e;
        if(!nc_parse_endpoint(q,&e)) return STORAGE_BAD_REQUEST;
        if(state!=T_IDLE && state!=T_FAILED) return NC_FAILED;
        stop(T_IDLE,true);
#ifdef GIZMO_NET_TLS
        secure_error=0; secure_flags=0;
        if(cmd==NC_TLS_CONNECT) {
            if(!tls_clock_ready()) return NC_CLOCK_REQUIRED;
            if(!tls_start(e.host,tls_tx,tls_rx,NULL)) return tls_failure();
            secure=true;
        }
#endif
        port=e.port; tcp_start=ms(); state=T_DNS;
        ip_addr_t ip;
        err_t rc=dns_gethostbyname(e.host,&ip,dns_done,(void*)(uintptr_t)epoch);
        if(rc==ERR_INPROGRESS) return 0;
        if(rc==ERR_OK && open_tcp(&ip)) return 0;
        stop(T_FAILED,true); return NC_FAILED;
    }
    if(cmd==NC_SEND) {
        unsigned n=q[0];
        if(!n||n>NC_CHUNK) return STORAGE_BAD_REQUEST;
#ifdef GIZMO_NET_TLS
        if(secure) {
            if(!secure_ready) return NC_AGAIN;
            int r=tls_write(q+1,n);
            return r<0?tls_failure():r==0?NC_AGAIN:0;
        }
#endif
        if(state!=T_UP||!pcb) return NC_FAILED;
        if(tcp_sndbuf(pcb)<n) return NC_AGAIN;
        err_t e=tcp_write(pcb,q+1,(u16_t)n,TCP_WRITE_FLAG_COPY);
        if(e==ERR_MEM) return NC_AGAIN;
        if(e!=ERR_OK) { stop(T_FAILED,false); return NC_FAILED; }
        tcp_output(pcb); return 0;
    }
    return STORAGE_UNSUPPORTED;
}
