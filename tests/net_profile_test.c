#include "net_profile.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main(void){
    net_profile_t a={.seq=0xffffffffu,.saved=true,.credentials={"test-network","fixture-passphrase"}},b;
    uint8_t page[PROFILE_BYTES];assert(profile_encode(page,&a)&&profile_decode(page,&b));
    assert(b.saved&&b.seq==a.seq&&!memcmp(&a.credentials,&b.credentials,sizeof a.credentials));
    assert(profile_newer(0,0xffffffffu)&&!profile_newer(0xffffffffu,0)&&!profile_newer(2,2));
    page[18]^=1;assert(!profile_decode(page,&b));assert(!b.saved&&b.credentials.password[0]==0);
    a.saved=false;a.seq=0;assert(profile_encode(page,&a)&&profile_decode(page,&b)&&!b.saved);
    for(unsigned i=12;i<252;i++)assert(!page[i]); /* tombstone contains no password */
    a.saved=true;memset(a.credentials.password,'x',sizeof a.credentials.password);assert(!profile_encode(page,&a));
    memset(page,0xff,sizeof page);assert(!profile_decode(page,&b));
    puts("PASS profile round trip, CRC rejection, sequence wrap, tombstone and bounds");
}
