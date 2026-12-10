/* Experimental outbound TCP. One poll context, no server, no automatic reconnect after a successful join.
 * Credentials held only during a bounded join except when explicitly saved to local flash. Backpressure via TCP window. */
#include "net_client.h"
#include "net_client_protocol.h"
#include "storage_service.h"
#ifdef GIZMO_NET_PERSIST
#include "profile_flash.h"
static profile_state_t profile_status;
static bool remember_pending,profile_error;
#endif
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
typedef enum { W_OFF,W_JOINING,W_RETRY,W_UP,W_FAILED,W_STARTING } wifi_t;
typedef enum { T_IDLE,T_DNS,T_CONNECTING,T_UP,T_EOF,T_FAILED } tcp_t;
static wifi_t wifi;
static tcp_t state;
static bool initialized,boot_join;
static nc_credentials_t join_credentials;
static unsigned join_attempt,join_limit=NC_JOIN_ATTEMPTS;
static int join_link,join_rc;
static const char *join_reason="not requested";
_Static_assert(CYW43_LINK_DOWN==NC_LINK_DOWN && CYW43_LINK_JOIN==NC_LINK_JOIN &&
    CYW43_LINK_NOIP==NC_LINK_NOIP && CYW43_LINK_UP==NC_LINK_UP &&
    CYW43_LINK_FAIL==NC_LINK_FAIL && CYW43_LINK_NONET==NC_LINK_NONET &&
    CYW43_LINK_BADAUTH==NC_LINK_AUTH,"CYW43 link status mapping changed");
static uint32_t wifi_start,tcp_start,epoch,last_poll;
static uint16_t port;
static struct tcp_pcb *pcb;
#define RX_CAP 2048u
static uint8_t rx[RX_CAP];
static unsigned head,count;
static uint32_t ms(void) { return to_ms_since_boot(get_absolute_time()); }
static void forget_join(void) {
    boot_join=false;
    nc_wipe(&join_credentials,sizeof join_credentials);
#ifdef GIZMO_NET_PERSIST
    remember_pending=false;
#endif
}
static bool start_join(void) {
    ++join_attempt;
    join_link=NC_LINK_DOWN;
    join_reason="associating";
    join_rc=cyw43_arch_wifi_connect_async(join_credentials.ssid,join_credentials.password,CYW43_AUTH_WPA2_AES_PSK);
    wifi_start=ms();
    if(join_rc) {
        join_reason="driver rejected join";
        if(boot_join&&join_attempt<NC_BOOT_ATTEMPTS) {
            cyw43_wifi_leave(&cyw43_state,CYW43_ITF_STA);
            wifi=W_RETRY;return true;
        }
        forget_join(); wifi=W_FAILED; return false;
    }
    wifi=W_JOINING; return true;
}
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
static uint8_t begin_join(const nc_credentials_t *c,bool remember,bool automatic) {
    if(wifi==W_JOINING || wifi==W_RETRY || wifi==W_UP)return NC_FAILED;
    join_attempt=0;join_limit=automatic?NC_BOOT_ATTEMPTS:NC_JOIN_ATTEMPTS; join_link=NC_LINK_DOWN; join_rc=0;
    if(!initialized) {
        join_rc=cyw43_arch_init();
        if(join_rc!=0) { forget_join();join_reason="radio init failed";wifi=W_FAILED;return NC_FAILED; }
        initialized=true;cyw43_arch_enable_sta_mode();
    }
    stop(T_IDLE,true);
    join_credentials=*c;boot_join=automatic;
#ifdef GIZMO_NET_PERSIST
    remember_pending=remember;profile_error=false;
#else
    (void)remember;
#endif
    return start_join()?0:NC_FAILED;
}
#ifdef GIZMO_NET_PERSIST
static uint8_t use_profile(bool automatic) {
    net_profile_t p;
    profile_status=profile_flash_load(&p);profile_error=false;
    uint8_t rc=profile_status==PROFILE_SAVED?begin_join(&p.credentials,false,automatic):
        profile_status==PROFILE_BLOCKED?STORAGE_IO:NC_OFFLINE;
    nc_wipe(&p,sizeof p);return rc;
}
void net_client_autostart(void) {
    /* Defer the first join until USB, CPU shell and radio power have
     * settled. No sleep in the normal service loop. */
    net_profile_t p;
    profile_status=profile_flash_load(&p);nc_wipe(&p,sizeof p);
    if(profile_status==PROFILE_SAVED) {
        wifi=W_STARTING;wifi_start=ms();boot_join=true;join_limit=NC_BOOT_ATTEMPTS;
        join_reason="startup settling";
    }
}
#endif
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
    uint32_t now=ms();
#ifdef GIZMO_NET_PERSIST
    if(wifi==W_STARTING) {
        if(now-wifi_start>=NC_BOOT_SETTLE_MS) {
            wifi=W_OFF;
            (void)use_profile(true);
            if(wifi==W_OFF)boot_join=false;
        }
        return;
    }
#endif
    if(!initialized) return;
    if(now-last_poll<2) return;
    last_poll=now; cyw43_arch_poll();
    int link=cyw43_tcpip_link_status(&cyw43_state,CYW43_ITF_STA);
    if(wifi==W_JOINING) {
        join_link=link;
        join_reason=nc_link_reason(link);
        nc_join_action_t action=boot_join?nc_boot_join_decide(link,now-wifi_start,join_attempt):nc_join_decide(link,now-wifi_start,join_attempt);
        if(action==NC_JOIN_OK) {
#ifdef GIZMO_NET_PERSIST
            if(remember_pending) {
                profile_error=!profile_flash_save(&join_credentials);
                net_profile_t p;profile_status=profile_flash_load(&p);nc_wipe(&p,sizeof p);
            }
#endif
            forget_join(); wifi=W_UP;
        } else if(action==NC_JOIN_RETRY || action==NC_JOIN_FAIL) {
            if(link>=NC_LINK_DOWN) join_reason=link==NC_LINK_NOIP || link==NC_LINK_JOIN?
                "DHCP timeout":"association timeout";
            cyw43_wifi_leave(&cyw43_state,CYW43_ITF_STA);
            if(action==NC_JOIN_RETRY) { wifi_start=ms(); wifi=W_RETRY; }
            else { forget_join(); wifi=W_FAILED; }
        }
    } else if(wifi==W_RETRY) {
        if(now-wifi_start>=(boot_join?nc_boot_retry_delay(join_attempt):NC_JOIN_RETRY_MS)) start_join();
    } else if(wifi==W_UP && link!=CYW43_LINK_UP) {
        join_link=link; join_reason="link lost";
        stop(T_FAILED,true); wifi=W_FAILED;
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
        static const char *const w[]={"off","joining","retrying","up","failed","starting"};
        static const char *const t[]={"idle","DNS","connecting","connected","EOF","failed"};
        const char *ip="0.0.0.0";
        char addr[16];
        unsigned long elapsed=(wifi==W_JOINING || wifi==W_RETRY || wifi==W_STARTING)?(unsigned long)((ms()-wifi_start)/1000u):0;
        if(wifi==W_UP && netif_default) { ip4addr_ntoa_r(netif_ip4_addr(netif_default),addr,sizeof addr); ip=addr; }
#ifdef GIZMO_NET_TLS
        int n=snprintf((char*)r+1,255,"Wi-Fi %s %s; %s (link %d rc %d, try %u/%u, %lus); TCP %s; TLS %s err %d flags %lx\r\n",w[wifi],ip,join_reason,join_link,join_rc,join_attempt,join_limit,elapsed,t[state],secure?(secure_ready?"verified":"handshake"):"off",secure_error,(unsigned long)secure_flags);
#else
        int n=snprintf((char*)r+1,255,"Wi-Fi %s %s; %s (link %d rc %d, try %u/%u, %lus); TCP %s\r\n",w[wifi],ip,join_reason,join_link,join_rc,join_attempt,join_limit,elapsed,t[state]);
#endif
        if(n<0 || n>=255) return STORAGE_IO;
#ifdef GIZMO_NET_PERSIST
        const char *pref=profile_status==PROFILE_SAVED?"saved":profile_status==PROFILE_BLOCKED?"blocked":"none";
        int added=snprintf((char*)r+1+n,255-(size_t)n,"Wi-Fi profile: %s%s%s\r\n",pref,remember_pending?" (save pending)":"",profile_error?" (flash error)":"");
        if(added<0||added>=255-n)return STORAGE_IO;
        n+=added;
#endif
        r[0]=(uint8_t)n; return 0;
    }
    if(cmd==NC_JOIN
#ifdef GIZMO_NET_PERSIST
        || cmd==NC_JOIN_SAVE
#endif
    ) {
        nc_credentials_t c;
        if(!nc_take_credentials(q,&c))return STORAGE_BAD_REQUEST;
        uint8_t rc;
#ifdef GIZMO_NET_PERSIST
        if(cmd==NC_JOIN_SAVE&&profile_status==PROFILE_BLOCKED)rc=STORAGE_IO;
        else {
            /* Explicit save of newly entered credentials can replace an
             * active association. Never save unless the new join succeeds. */
            if(cmd==NC_JOIN_SAVE&&wifi==W_UP) {
                stop(T_IDLE,true);cyw43_wifi_leave(&cyw43_state,CYW43_ITF_STA);
                forget_join();wifi=W_OFF;
            }
            rc=begin_join(&c,cmd==NC_JOIN_SAVE,false);
        }
#else
        rc=begin_join(&c,false,false);
#endif
        nc_wipe(&c,sizeof c);return rc;
    }
    if(cmd==NC_LEAVE
#ifdef GIZMO_NET_PERSIST
        ||cmd==NC_FORGET
#endif
    ) {
        stop(T_IDLE,true);forget_join();
        if(initialized)cyw43_wifi_leave(&cyw43_state,CYW43_ITF_STA);
        wifi=W_OFF;join_attempt=0;join_limit=NC_JOIN_ATTEMPTS;join_link=NC_LINK_DOWN;join_rc=0;join_reason="left by user";
#ifdef GIZMO_NET_PERSIST
        if(cmd==NC_FORGET){
            profile_error=!profile_flash_forget();
            net_profile_t p;profile_status=profile_flash_load(&p);nc_wipe(&p,sizeof p);
            return profile_error?STORAGE_IO:0;
        }
#endif
        return 0;
    }
#ifdef GIZMO_NET_PERSIST
    if(cmd==NC_USE_SAVED)return use_profile(false);
#endif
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

bool net_client_wifi_up(void) { return initialized && wifi==W_UP; }
