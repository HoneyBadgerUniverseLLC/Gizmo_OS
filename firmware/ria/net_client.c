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
}
uint8_t net_client_service(uint8_t *ram,uint8_t cmd) {
    uint8_t *q=ram+STORAGE_REQ_ADDR,*r=ram+STORAGE_RESP_ADDR;
    r[0]=0;
    if(cmd==NC_STATUS) {
        static const char *const w[]={"off","joining","up","failed"};
        static const char *const t[]={"idle","DNS","connecting","connected","EOF","failed"};
        const char *ip="0.0.0.0";
        char addr[16];
        if(wifi==W_UP && netif_default) { ip4addr_ntoa_r(netif_ip4_addr(netif_default),addr,sizeof addr); ip=addr; }
        int n=snprintf((char*)r+1,255,"Wi-Fi %s %s; TCP %s\r\n",w[wifi],ip,t[state]);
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
        if(state==T_UP) return 0;
        if(state==T_DNS||state==T_CONNECTING) return NC_PENDING;
        return state==T_EOF?NC_EOF:NC_FAILED;
    }
    if(cmd==NC_RECV) {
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
    if(cmd==NC_CONNECT) {
        nc_endpoint_t e;
        if(!nc_parse_endpoint(q,&e)) return STORAGE_BAD_REQUEST;
        if(state!=T_IDLE && state!=T_FAILED) return NC_FAILED;
        stop(T_IDLE,true); port=e.port; tcp_start=ms(); state=T_DNS;
        ip_addr_t ip;
        err_t rc=dns_gethostbyname(e.host,&ip,dns_done,(void*)(uintptr_t)epoch);
        if(rc==ERR_INPROGRESS) return 0;
        if(rc==ERR_OK && open_tcp(&ip)) return 0;
        stop(T_FAILED,true); return NC_FAILED;
    }
    if(cmd==NC_SEND) {
        unsigned n=q[0];
        if(state!=T_UP||!pcb) return NC_FAILED;
        if(!n||n>NC_CHUNK) return STORAGE_BAD_REQUEST;
        if(tcp_sndbuf(pcb)<n) return NC_AGAIN;
        err_t e=tcp_write(pcb,q+1,(u16_t)n,TCP_WRITE_FLAG_COPY);
        if(e==ERR_MEM) return NC_AGAIN;
        if(e!=ERR_OK) { stop(T_FAILED,false); return NC_FAILED; }
        tcp_output(pcb); return 0;
    }
    return STORAGE_UNSUPPORTED;
}
