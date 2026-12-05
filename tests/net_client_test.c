#include "net_client_protocol.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main(void) {
    uint8_t q[256]={4,8}; nc_credentials_t c; nc_endpoint_t e;
    memcpy(q+2,"testpassword",12);
    assert(nc_take_credentials(q,&c));
    assert(!strcmp(c.ssid,"test")&&!strcmp(c.password,"password"));
    for(unsigned i=0;i<sizeof q;i++) assert(q[i]==0);
    q[0]=33; q[1]=8; assert(!nc_take_credentials(q,&c));
    for(unsigned i=0;i<sizeof c;i++) assert(((uint8_t*)&c)[i]==0);
    q[0]=11;q[1]=3;memcpy(q+2,"example.org443",14);
    assert(nc_parse_endpoint(q,&e)&&e.port==443&&!strcmp(e.host,"example.org"));
    q[2]=' '; assert(!nc_parse_endpoint(q,&e)); q[2]='e';
    q[1]=5;memcpy(q+13,"65536",5); assert(!nc_parse_endpoint(q,&e));
    memcpy(q+13,"65535",5); assert(nc_parse_endpoint(q,&e)&&e.port==65535);
    assert(nc_join_decide(NC_LINK_NOIP,20000,1)==NC_JOIN_WAIT);
    assert(nc_join_decide(NC_LINK_JOIN,59999,1)==NC_JOIN_WAIT);
    assert(nc_join_decide(NC_LINK_NOIP,60000,1)==NC_JOIN_RETRY);
    assert(nc_join_decide(NC_LINK_NOIP,60000,2)==NC_JOIN_FAIL);
    assert(nc_join_decide(NC_LINK_UP,60000,2)==NC_JOIN_OK);
    assert(nc_join_decide(NC_LINK_AUTH,0,1)==NC_JOIN_FAIL);
    assert(nc_join_decide(NC_LINK_NONET,0,1)==NC_JOIN_RETRY);
    assert(nc_join_decide(NC_LINK_FAIL,0,2)==NC_JOIN_FAIL);
    assert(nc_join_decide(NC_LINK_DOWN,59999,2)==NC_JOIN_WAIT);
    assert(!strcmp(nc_link_reason(NC_LINK_NOIP),"waiting for DHCP"));
    assert(!strcmp(nc_link_reason(NC_LINK_AUTH),"authentication rejected"));
    assert(nc_boot_join_decide(NC_LINK_AUTH,100,1)==NC_JOIN_WAIT);
    assert(nc_boot_join_decide(NC_LINK_AUTH,1500,1)==NC_JOIN_RETRY);
    assert(nc_boot_join_decide(NC_LINK_AUTH,1500,2)==NC_JOIN_FAIL);
    assert(nc_boot_join_decide(NC_LINK_NONET,100,3)==NC_JOIN_WAIT);
    assert(nc_boot_join_decide(NC_LINK_NONET,1500,3)==NC_JOIN_RETRY);
    assert(nc_boot_join_decide(NC_LINK_NOIP,59999,4)==NC_JOIN_WAIT);
    assert(nc_boot_join_decide(NC_LINK_NOIP,60000,4)==NC_JOIN_FAIL);
    assert(nc_boot_join_decide(NC_LINK_UP,0,4)==NC_JOIN_OK);
    assert(nc_boot_retry_delay(1)==5000&&nc_boot_retry_delay(2)==10000&&nc_boot_retry_delay(3)==20000);
    puts("PASS deferred boot policy: transient errors, bounded auth retry, DHCP window, backoff");
    puts("PASS credential limits, scrubbing, endpoint validation, join timing, bounded retries and diagnostics");
}
