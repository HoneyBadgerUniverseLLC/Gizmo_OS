#include "profile_flash.h"
#ifdef GIZMO_RIA_AUDIO
#include "audio_hw.h"
#endif
#include <hardware/flash.h>
#include <hardware/regs/addressmap.h>
#include <pico/flash.h>
#include <pico/stdlib.h>
#include <string.h>
/* Pico 2 / 2 W have 4 MiB flash. Reserve the two sectors preceding the last sector, refuse any
 * nonempty foreign data and never touch an overlapping firmware image.
 * RIA uses only core 0; writes occur outside a PIO bus phase. */
#define SLOT_BASE (PICO_FLASH_SIZE_BYTES-3u*FLASH_SECTOR_SIZE)
/* Last sector is reserved: stock RIA recovery snapshot contains data there. */
_Static_assert(PROFILE_BYTES==FLASH_PAGE_SIZE,"page size");
_Static_assert(PICO_FLASH_SIZE_BYTES==4*1024*1024,"profile layout requires 4MiB");
extern const uint8_t __flash_binary_end;
typedef enum { BLANK,VALID,FOREIGN } slot_kind_t;
typedef struct {slot_kind_t kind;net_profile_t p;} slot_t;
static uint32_t offset(unsigned i){return SLOT_BASE+i*FLASH_SECTOR_SIZE;}
static const uint8_t *address(unsigned i){return (const uint8_t *)(XIP_BASE+offset(i));}
static bool fits(void){
#ifdef GIZMO_PROFILE_TEST
    extern bool profile_test_fits;
    return profile_test_fits;
#else
    return (uintptr_t)&__flash_binary_end<=(uintptr_t)(XIP_BASE+SLOT_BASE);
#endif
}
static bool erased(const uint8_t *p,unsigned n){while(n--)if(*p++!=0xff)return false;return true;}
static void read_slot(unsigned i,slot_t *s){
    memset(s,0,sizeof *s);const uint8_t *p=address(i);
    if(erased(p,FLASH_SECTOR_SIZE)){s->kind=BLANK;return;}
    s->kind=profile_decode(p,&s->p)&&erased(p+PROFILE_BYTES,FLASH_SECTOR_SIZE-PROFILE_BYTES)?VALID:FOREIGN;
}
static int latest(const slot_t s[2]){
    if(s[0].kind!=VALID)return s[1].kind==VALID?1:-1;
    return s[1].kind==VALID&&profile_newer(s[1].p.seq,s[0].p.seq)?1:0;
}
profile_state_t profile_flash_load(net_profile_t *p){
    nc_wipe(p,sizeof *p);if(!fits())return PROFILE_BLOCKED;
    slot_t s[2];read_slot(0,s);read_slot(1,s+1);int k=latest(s);
    /* Refuse automatic use of ambiguous/foreign sectors. An interrupted
     * commit leaves the previous valid record intact but requires review. */
    profile_state_t state=PROFILE_NONE;
    if(s[0].kind==FOREIGN||s[1].kind==FOREIGN)state=PROFILE_BLOCKED;
    else if(k>=0&&s[k].p.saved){*p=s[k].p;state=PROFILE_SAVED;}
    nc_wipe(s,sizeof s);return state;
}
typedef struct {uint32_t off;const uint8_t *page;} write_t;
static void program(void *arg){write_t *w=arg;flash_range_erase(w->off,FLASH_SECTOR_SIZE);if(w->page)flash_range_program(w->off,w->page,FLASH_PAGE_SIZE);}
static bool write_slot(unsigned i,const uint8_t *page){
#ifdef GIZMO_RIA_AUDIO
    audio_hw_mute(); /* Never leave a non-neutral sample held during flash stall. */
#endif
    write_t w={offset(i),page};
    if(flash_safe_execute(program,&w,1000)!=PICO_OK)return false;
    return page?memcmp(address(i),page,PROFILE_BYTES)==0&&erased(address(i)+PROFILE_BYTES,FLASH_SECTOR_SIZE-PROFILE_BYTES):erased(address(i),FLASH_SECTOR_SIZE);
}
static bool update(const nc_credentials_t *c){
    if(!fits())return false;
    slot_t s[2];read_slot(0,s);read_slot(1,s+1);int k=latest(s);
    bool ok=false;net_profile_t p={0};uint8_t page[PROFILE_BYTES];
    if(s[0].kind==FOREIGN||s[1].kind==FOREIGN)goto done;
    if(c&&k>=0&&s[k].p.saved&&!memcmp(c,&s[k].p.credentials,sizeof *c)){ok=true;goto done;}
    if(!c&&k<0){ok=true;goto done;}
    p.seq=k<0?1:s[k].p.seq+1u;p.saved=c!=NULL;if(c)p.credentials=*c;
    unsigned dest=k==0?1:0;
    if(!profile_encode(page,&p)||!write_slot(dest,page))goto done;
    /* On forget, write and verify a tombstone before erasing the old
     * credential sector. No claim of forensic secure erasure. */
    if(!c&&k>=0&&!write_slot((unsigned)k,NULL))goto done;
    ok=true;
done:
    nc_wipe(s,sizeof s);nc_wipe(&p,sizeof p);nc_wipe(page,sizeof page);return ok;
}
bool profile_flash_save(const nc_credentials_t *c){return c&&update(c);}
bool profile_flash_forget(void){return update(NULL);}
