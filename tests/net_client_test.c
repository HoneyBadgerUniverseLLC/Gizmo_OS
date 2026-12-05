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
    puts("PASS credential limits, scrubbing, endpoint validation");
}
