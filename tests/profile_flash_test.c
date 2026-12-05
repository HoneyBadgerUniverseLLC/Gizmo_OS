#include "profile_flash.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <hardware/flash.h>
uint8_t fake_flash[12288];
bool profile_test_fits=true;
static unsigned writes,fail_at;
static bool torn;
static unsigned index_for(uint32_t off,size_t n){
    assert(off>=PICO_FLASH_SIZE_BYTES-12288);
    unsigned i=off-(PICO_FLASH_SIZE_BYTES-12288);
    assert(i<=8192&&n<=8192-i);return i;
}
void flash_range_erase(uint32_t off,size_t n){
    assert(n==FLASH_SECTOR_SIZE&&off%FLASH_SECTOR_SIZE==0);
    memset(fake_flash+index_for(off,n),0xff,n);
}
void flash_range_program(uint32_t off,const uint8_t *page,size_t n){
    assert(n==FLASH_PAGE_SIZE&&off%FLASH_PAGE_SIZE==0);
    unsigned i=index_for(off,n);
    for(unsigned k=0;k<(torn?16:n);k++)fake_flash[i+k]&=page[k];
}
int flash_safe_execute(void (*fn)(void*),void *arg,uint32_t timeout){
    assert(timeout==1000);writes++;if(writes==fail_at)return -1;fn(arg);return 0;
}
int main(void){
    net_profile_t p;nc_credentials_t a={"fixture","fixture-pass-a"},b={"another","fixture-pass-b"};
    memset(fake_flash,0xff,sizeof fake_flash);
    memset(fake_flash+8192,0x5a,256); /* pre-existing stock sector */
    assert(profile_flash_load(&p)==PROFILE_NONE);
    assert(profile_flash_save(&a));assert(profile_flash_load(&p)==PROFILE_SAVED&&!strcmp(p.credentials.ssid,"fixture"));
    unsigned old=writes;assert(profile_flash_save(&a)&&writes==old);
    assert(profile_flash_save(&b));assert(profile_flash_load(&p)==PROFILE_SAVED&&!strcmp(p.credentials.ssid,"another"));
    fail_at=writes+1;assert(!profile_flash_forget());assert(profile_flash_load(&p)==PROFILE_SAVED);
    fail_at=writes+2;assert(!profile_flash_forget());assert(profile_flash_load(&p)==PROFILE_NONE);
    fail_at=0;assert(profile_flash_forget());assert(profile_flash_load(&p)==PROFILE_NONE);
    for(unsigned i=0;i<sizeof fake_flash-14;i++)assert(memcmp(fake_flash+i,"fixture-pass-",13)!=0);
    assert(profile_flash_save(&a));
    torn=true;assert(!profile_flash_save(&b));assert(profile_flash_load(&p)==PROFILE_BLOCKED);
    old=writes;assert(!profile_flash_forget()&&writes==old);torn=false;
    for(unsigned i=8192;i<12288;i++)assert(fake_flash[i]==(i<8448?0x5a:0xff));
    memset(fake_flash,0xff,sizeof fake_flash);fake_flash[4095]=42;
    old=writes;assert(profile_flash_load(&p)==PROFILE_BLOCKED&&!profile_flash_save(&a)&&writes==old);
    memset(fake_flash,0xff,sizeof fake_flash);profile_test_fits=false;
    assert(profile_flash_load(&p)==PROFILE_BLOCKED&&!profile_flash_save(&a)&&writes==old);
    puts("PASS flash journal save, no-op, reload, tombstone, failed/torn write, foreign sector and overlap guards");
}
