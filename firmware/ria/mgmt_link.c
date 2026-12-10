/* Shared lwIP poll context: no second radio init, no second Wi-Fi profile. */
#include "mgmt_link.h"
#include "gizmo_mgmt_key.h"
#include <pico/stdlib.h>
#include <lwip/tcp.h>
#include <lwip/netif.h>
#include <string.h>
static struct tcp_pcb *listener,*peer;
static net_diag_t session;
static net_diag_command_fn handler;
static void *handler_ctx;
static uint32_t connected_at;
static const uint8_t key[32]=GIZMO_MGMT_KEY;
static void forget(void){peer=NULL;memset(&session,0,sizeof session);}
static void abort_peer(void){
    if(peer){struct tcp_pcb *p=peer;tcp_arg(p,NULL);tcp_err(p,NULL);tcp_recv(p,NULL);forget();tcp_abort(p);}
}
static void disconnected(void *ctx,err_t err){(void)ctx;(void)err;forget();}
static size_t send_frame(void *ctx,const uint8_t *p,size_t n){
    (void)ctx;if(!peer||tcp_sndbuf(peer)<n)return 0;
    if(tcp_write(peer,p,(u16_t)n,TCP_WRITE_FLAG_COPY)!=ERR_OK)return 0;
    tcp_output(peer);return n;
}
static err_t recv_frame(void *ctx,struct tcp_pcb *p,struct pbuf *buf,err_t err){
    (void)ctx;
    if(!buf){tcp_arg(p,NULL);tcp_err(p,NULL);tcp_recv(p,NULL);forget();
        if(tcp_close(p)!=ERR_OK){tcp_abort(p);return ERR_ABRT;}return ERR_OK;}
    if(err!=ERR_OK){pbuf_free(buf);abort_peer();return ERR_ABRT;}
    uint8_t chunk[128];u16_t at=0;
    while(at<buf->tot_len){
        u16_t n=buf->tot_len-at;if(n>sizeof chunk)n=sizeof chunk;
        pbuf_copy_partial(buf,chunk,n,at);at+=n;
        net_diag_feed(&session,chunk,n,to_ms_since_boot(get_absolute_time()));
        if(session.state==NET_DIAG_ST_CLOSED)break;
    }
    tcp_recved(p,buf->tot_len);pbuf_free(buf);
    if(session.state==NET_DIAG_ST_CLOSED){
        /* Flush any queued final response; peer can close normally. */
        tcp_arg(p,NULL);tcp_recv(p,NULL);tcp_err(p,NULL);forget();
        if(tcp_close(p)!=ERR_OK){tcp_abort(p);return ERR_ABRT;}
    }
    return ERR_OK;
}
static err_t accept_peer(void *ctx,struct tcp_pcb *p,err_t err){
    (void)ctx;if(err!=ERR_OK||!p)return ERR_VAL;
    if(peer||!netif_default||!IP_IS_V4(&p->remote_ip)||
       !ip4_addr_netcmp(ip_2_ip4(&p->remote_ip),netif_ip4_addr(netif_default),netif_ip4_netmask(netif_default))){
        tcp_abort(p);return ERR_ABRT;
    }
    peer=p;connected_at=to_ms_since_boot(get_absolute_time());
    net_diag_init(&session,key,sizeof key,send_frame,NULL,handler,handler_ctx);
    session.extended_commands=true;
    tcp_recv(p,recv_frame);tcp_err(p,disconnected);return ERR_OK;
}
void mgmt_link_init(net_diag_command_fn fn,void *ctx){handler=fn;handler_ctx=ctx;}
void mgmt_link_poll(bool up){
    if(!up){abort_peer();if(listener){tcp_close(listener);listener=NULL;}return;}
    if(!listener){
        struct tcp_pcb *p=tcp_new_ip_type(IPADDR_TYPE_V4);if(!p)return;
        if(tcp_bind(p,IP_ADDR_ANY,NET_DIAG_PORT)!=ERR_OK){tcp_abort(p);return;}
        listener=tcp_listen_with_backlog(p,1);
        if(!listener){tcp_abort(p);return;}tcp_accept(listener,accept_peer);
    }
    if(peer){
        uint32_t now=to_ms_since_boot(get_absolute_time());
        net_diag_tick(&session,now);
        if(session.state==NET_DIAG_ST_CLOSED||
           (session.state==NET_DIAG_ST_IDLE&&now-connected_at>NET_DIAG_HANDSHAKE_MS))abort_peer();
    }
}
