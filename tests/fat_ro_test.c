#include "../firmware/common/fat_ro.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    bool fat32, mbr, bad_chain, fail_data, bad_size;
    uint32_t base, fat, root, data, total;
    unsigned reads;
} disk_t;
static void w16(uint8_t *p,uint16_t v) { p[0]=v; p[1]=v>>8; }
static void w32(uint8_t *p,uint32_t v) { w16(p,v); w16(p+2,v>>16); }
static void sig(uint8_t *p) { p[510]=0x55; p[511]=0xaa; }
static void entry(uint8_t *p,const char *name,uint8_t attr,uint32_t cl,uint32_t size) {
    memcpy(p,name,11); p[11]=attr; w16(p+20,cl>>16); w16(p+26,cl); w32(p+28,size);
}
static disk_t disk(bool fat32,bool mbr) {
    disk_t d={.fat32=fat32,.mbr=mbr,.base=mbr?2048:0,.total=fat32?70000:5000};
    d.fat=d.base+1; d.root=d.fat+(fat32?550:20); d.data=d.root+(fat32?0:2);
    return d;
}
static bool read_sector(void *ctx,uint32_t lba,uint8_t *p) {
    disk_t *d=ctx; ++d->reads;
    assert(lba<d->base+d->total);
    memset(p,0,512);
    if(d->mbr && lba==0) {
        p[450]=d->fat32?0x0c:0x06; w32(p+454,d->base); w32(p+458,d->total); sig(p);
    } else if(lba==d->base) {
        p[0]=0xeb; w16(p+11,512); p[13]=1; w16(p+14,1); p[16]=1;
        if(d->fat32) { w32(p+32,d->bad_size?0xffffffff:d->total); w32(p+36,550); w32(p+44,2); }
        else { w16(p+17,32); w16(p+19,d->bad_size?65000:d->total); w16(p+22,20); }
        sig(p);
    } else if(lba==d->fat) {
        if(d->fat32) { w32(p+8,7); w32(p+12,d->bad_chain?0x0ffffff7:5); w32(p+20,0x0fffffff); w32(p+24,9); w32(p+28,0x0fffffff); w32(p+36,0x0fffffff); }
        else { w16(p+6,d->bad_chain?0xfff7:5); w16(p+10,0xffff); w16(p+12,9); w16(p+18,0xffff); }
    } else if(lba==d->root) {
        memset(p,0xe5,512);
        if(!d->fat32) memset(p,0,512);
        entry(p,"VOLUME     ",8,0,0);
        entry(p+32,"LONGNAME   ",0x0f,0,0);
        entry(p+64,"HELLO   TXT",0x20,3,700);
        entry(p+96,"EMPTY   TXT",0x20,0,0);
        if(!d->fat32) entry(p+128,"SUBDIR     ",0x10,6,0);
    } else if(d->fat32 && lba==d->data+5) {
        entry(p,"SUBDIR     ",0x10,6,0);
    } else if(lba==d->data+4) {
        memset(p,0xe5,512);
        entry(p,".          ",0x10,6,0);
        entry(p+32,"..         ",0x10,d->fat32?2:0,0);
    } else if(lba==d->data+7) {
        entry(p,"INNER   TXT",0x20,3,700);
    } else if(lba==d->data+1 || lba==d->data+3) {
        if(d->fail_data && lba==d->data+3) return false;
        memset(p,lba==d->data+1?'A':'B',512);
    }
    return true;
}
static void test(bool fat32,bool mbr) {
    disk_t d=disk(fat32,mbr); fat_ro_t fs; fat_ro_dir_t it; fat_ro_entry_t e;
    uint8_t bytes[800]; size_t n;
    assert(fat_ro_mount(&fs,read_sector,&d,d.base+d.total)==FAT_RO_OK);
    assert(fs.bits==(fat32?32:16));
    fat_ro_root(&fs,&it);
    assert(fat_ro_next(&fs,&it,&e)==FAT_RO_OK && !strcmp(e.name,"HELLO.TXT"));
    assert(fat_ro_next(&fs,&it,&e)==FAT_RO_OK && !strcmp(e.name,"EMPTY.TXT"));
    assert(fat_ro_next(&fs,&it,&e)==FAT_RO_OK && !strcmp(e.name,"SUBDIR"));
    assert(fat_ro_read(&fs,&e,0,bytes,1,&n)==FAT_RO_UNSUPPORTED);
    assert(fat_ro_next(&fs,&it,&e)==FAT_RO_END);
    assert(fat_ro_next(&fs,&it,&e)==FAT_RO_END);
    assert(fat_ro_open_dir(&fs,&e,&it)==FAT_RO_OK);
    assert(fat_ro_next(&fs,&it,&e)==FAT_RO_OK && !strcmp(e.name,"INNER.TXT"));
    assert(fat_ro_read(&fs,&e,0,bytes,1,&n)==FAT_RO_OK && n==1 && bytes[0]=='A');
    assert(fat_ro_next(&fs,&it,&e)==FAT_RO_END);
    assert(fat_ro_find(&fs,"hello.txt",&e)==FAT_RO_OK);
    assert(fat_ro_read(&fs,&e,0,bytes,sizeof bytes,&n)==FAT_RO_OK && n==700);
    for(size_t i=0;i<n;++i) assert(bytes[i]==(i<512?'A':'B'));
    assert(fat_ro_read(&fs,&e,500,bytes,32,&n)==FAT_RO_OK && n==32);
    for(size_t i=0;i<n;++i) assert(bytes[i]==(i<12?'A':'B'));
    assert(fat_ro_read(&fs,&e,701,bytes,1,&n)==FAT_RO_RANGE);
    d.bad_chain=true;
    assert(fat_ro_read(&fs,&e,0,bytes,700,&n)==FAT_RO_FORMAT && n==512);
    d.bad_chain=false; d.fail_data=true;
    assert(fat_ro_read(&fs,&e,0,bytes,700,&n)==FAT_RO_IO && n==512);
    assert(fat_ro_find(&fs,"empty.txt",&e)==FAT_RO_OK);
    assert(fat_ro_read(&fs,&e,0,bytes,1,&n)==FAT_RO_OK && n==0);
    assert(fat_ro_find(&fs,"missing",&e)==FAT_RO_NOT_FOUND);
    d.bad_size=true;
    assert(fat_ro_mount(&fs,read_sector,&d,d.base+d.total)==FAT_RO_FORMAT);
    assert(fat_ro_find(&fs,"hello.txt",&e)==FAT_RO_FORMAT);
    assert(fat_ro_mount(&fs,read_sector,&d,0)==FAT_RO_RANGE);
    puts(fat32?(mbr?"PASS FAT32 MBR":"PASS FAT32 superfloppy"):(mbr?"PASS FAT16 MBR":"PASS FAT16 superfloppy"));
}
int main(void) {
    test(false,false); test(false,true); test(true,false); test(true,true);
    puts("PASS fragmented root/file, short names, empty file, bad chain, I/O and range checks");
}
