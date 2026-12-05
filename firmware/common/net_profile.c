#include "net_profile.h"
#include <string.h>
static void put32(uint8_t *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));}
static uint32_t get32(const uint8_t *p){uint32_t v=0;for(unsigned i=0;i<4;i++)v|=(uint32_t)p[i]<<(8*i);return v;}
static uint32_t crc(const uint8_t *p,unsigned n){
    uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));}return ~c;
}
static unsigned bounded_len(const char *s,unsigned cap){unsigned n=0;while(n<cap&&s[n])n++;return n;}
bool profile_newer(uint32_t a,uint32_t b){uint32_t d=a-b;return d&&d<0x80000000u;}
bool profile_encode(uint8_t page[PROFILE_BYTES],const net_profile_t *p){
    memset(page,0,PROFILE_BYTES);
    memcpy(page,"GZP1",4);page[4]=1;page[5]=p->saved?1:0;put32(page+8,p->seq);
    if(p->saved){
        unsigned s=bounded_len(p->credentials.ssid,33),k=bounded_len(p->credentials.password,64);
        if(!s||s>32||k<8||k>63)return false;
        page[12]=(uint8_t)s;page[13]=(uint8_t)k;
        memcpy(page+14,p->credentials.ssid,s);memcpy(page+14+s,p->credentials.password,k);
        for(unsigned i=0;i<s+k;i++)if(page[14+i]<32||page[14+i]>126)return false;
    }
    put32(page+252,crc(page,252));return true;
}
bool profile_decode(const uint8_t page[PROFILE_BYTES],net_profile_t *p){
    nc_wipe(p,sizeof *p);
    if(memcmp(page,"GZP1",4)||page[4]!=1||page[5]>1||get32(page+252)!=crc(page,252))return false;
    if(page[5]){
        uint8_t q[256]={0};memcpy(q,page+12,97);
        if(!nc_take_credentials(q,&p->credentials))return false;
    }else if(page[12]||page[13])return false;
    p->saved=page[5]!=0;p->seq=get32(page+8);return true;
}
