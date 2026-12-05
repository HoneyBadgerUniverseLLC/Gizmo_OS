#include "net_client_protocol.h"
#include <string.h>
void nc_wipe(void *p,unsigned n) { volatile uint8_t *b=p; while(n--) *b++=0; }
bool nc_take_credentials(uint8_t q[256],nc_credentials_t *out) {
    unsigned s=q[0],p=q[1];
    nc_wipe(out,sizeof *out);
    bool ok=s>=1 && s<=32 && p>=8 && p<=63;
    if(ok) {
        for(unsigned i=0;i<s+p;i++) if(q[2+i]<32 || q[2+i]>126) { ok=false; break; }
        if(ok) { memcpy(out->ssid,q+2,s); memcpy(out->password,q+2+s,p); }
    }
    nc_wipe(q,256); return ok;
}
bool nc_parse_endpoint(const uint8_t q[256],nc_endpoint_t *out) {
    unsigned h=q[0],p=q[1]; uint32_t port=0;
    memset(out,0,sizeof *out);
    if(!h || h>63 || !p || p>5) return false;
    for(unsigned i=0;i<h;i++) {
        uint8_t a=q[2+i];
        if(!((a>='a'&&a<='z')||(a>='A'&&a<='Z')||(a>='0'&&a<='9')||a=='.'||a=='-')) return false;
    }
    for(unsigned i=0;i<p;i++) {
        uint8_t a=q[2+h+i]; if(a<'0'||a>'9') return false; port=port*10u+a-'0';
    }
    if(!port || port>65535) return false;
    memcpy(out->host,q+2,h); out->port=(uint16_t)port; return true;
}

nc_join_action_t nc_join_decide(int link,uint32_t elapsed,unsigned attempt) {
    if(link==NC_LINK_UP) return NC_JOIN_OK;
    if(link==NC_LINK_AUTH) return NC_JOIN_FAIL;
    if(link>=NC_LINK_DOWN && elapsed<NC_JOIN_TIMEOUT_MS) return NC_JOIN_WAIT;
    return attempt<NC_JOIN_ATTEMPTS?NC_JOIN_RETRY:NC_JOIN_FAIL;
}
/* Saved-profile startup only: let transient link states settle, retry
 * one early authentication failure, and bound all other retries. */
nc_join_action_t nc_boot_join_decide(int link,uint32_t elapsed,unsigned attempt) {
    if(link==NC_LINK_UP)return NC_JOIN_OK;
    if(link<NC_LINK_DOWN&&elapsed<NC_BOOT_ERROR_GRACE_MS)return NC_JOIN_WAIT;
    if(link==NC_LINK_AUTH)return attempt==1?NC_JOIN_RETRY:NC_JOIN_FAIL;
    if(link>=NC_LINK_DOWN&&elapsed<NC_JOIN_TIMEOUT_MS)return NC_JOIN_WAIT;
    return attempt<NC_BOOT_ATTEMPTS?NC_JOIN_RETRY:NC_JOIN_FAIL;
}
uint32_t nc_boot_retry_delay(unsigned attempt) {
    return attempt<=1?5000u:attempt==2?10000u:20000u;
}
const char *nc_link_reason(int link) {
    switch(link) {
    case NC_LINK_AUTH: return "authentication rejected";
    case NC_LINK_NONET: return "SSID not found";
    case NC_LINK_FAIL: return "association failed";
    case NC_LINK_DOWN: return "associating";
    case NC_LINK_JOIN: return "associated, waiting for IP";
    case NC_LINK_NOIP: return "waiting for DHCP";
    case NC_LINK_UP: return "DHCP complete";
    default: return "unknown link status";
    }
}
