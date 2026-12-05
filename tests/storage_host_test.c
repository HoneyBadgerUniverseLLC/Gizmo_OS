#include "storage_host.h"
#include <pico/stdlib.h>
#include <tusb.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t now, size=512, count=10000;
static bool ready=true, submit=true;
static enum { GOOD, FAILED, RESIDUE, TIMEOUT, REMOVE } mode;
static tuh_msc_complete_cb_t callback;
static uintptr_t arg;
static uint8_t addr, *buffer;
static unsigned requests;
absolute_time_t make_timeout_time_ms(uint32_t ms) { return now+ms; }
bool time_reached(absolute_time_t deadline) { return now>=deadline; }
uint32_t tuh_msc_get_block_size(uint8_t a,uint8_t l) {(void)a;(void)l;return size;}
uint32_t tuh_msc_get_block_count(uint8_t a,uint8_t l) {(void)a;(void)l;return count;}
bool tuh_msc_ready(uint8_t a) {(void)a;return ready;}
bool tuh_msc_read10(uint8_t a,uint8_t l,void *b,uint32_t lba,uint16_t n,tuh_msc_complete_cb_t cb,uintptr_t u) {
    assert(l==0 && n==1 && lba<count);
    ++requests;
    if (!submit) return false;
    addr=a;buffer=b;callback=cb;arg=u;return true;
}
static void finish(void) {
    mock_csw_t csw={.status=mode==FAILED?1:0,.data_residue=mode==RESIDUE?1:0};
    tuh_msc_complete_data_t data={.csw=&csw,.user_arg=arg};
    memset(buffer,0xa5,512);
    callback(addr,&data);
}
void tuh_task_ext(uint32_t ms,bool wait) {
    (void)ms;(void)wait;now+=100;
    if(mode==REMOVE) tuh_msc_umount_cb(addr);
    else if(mode!=TIMEOUT) finish();
}
int main(void) {
    uint8_t out[512]; memset(out,0x77,sizeof out);
    assert(!storage_host_read(NULL,0,out));
    size=4096; tuh_msc_mount_cb(1); assert(!storage_host_sectors());
    size=512; tuh_msc_mount_cb(1); assert(storage_host_sectors()==count);
    tuh_msc_mount_cb(2); tuh_msc_umount_cb(2); assert(storage_host_sectors()==count);
    assert(!storage_host_read(NULL,count,out) && !requests);
    ready=false;assert(!storage_host_read(NULL,0,out));ready=true;
    submit=false;assert(!storage_host_read(NULL,0,out));submit=true;
    mode=FAILED;assert(!storage_host_read(NULL,0,out) && out[0]==0x77);
    mode=RESIDUE;assert(!storage_host_read(NULL,0,out) && out[0]==0x77);
    mode=GOOD;assert(storage_host_read(NULL,0,out) && out[0]==0xa5 && out[511]==0xa5);
    memset(out,0x77,sizeof out);
    mode=TIMEOUT;assert(!storage_host_read(NULL,0,out) && out[0]==0x77);
    unsigned old=requests;assert(!storage_host_read(NULL,1,out) && requests==old);
    mode=GOOD;finish();assert(out[0]==0x77);
    assert(storage_host_read(NULL,1,out) && out[0]==0xa5);
    mode=REMOVE;assert(!storage_host_read(NULL,0,out) && !storage_host_sectors());
    tuh_msc_mount_cb(1);mode=GOOD;assert(storage_host_read(NULL,0,out));
    fat_ro_t fs; assert(storage_host_mount(&fs)==FAT_RO_FORMAT);
    tuh_msc_umount_cb(1);assert(storage_host_mount(&fs)==FAT_RO_IO);
    puts("PASS read-only MSC transport: bounds, failure, residue, timeout, late completion, removal, reattach");
}
