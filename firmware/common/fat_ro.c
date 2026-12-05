#include "fat_ro.h"
#include <string.h>

static uint16_t le16(const uint8_t *p) {
    return (uint16_t)(p[0] | (uint16_t)p[1] << 8);
}
static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static fat_ro_result_t sector(fat_ro_t *fs, uint32_t lba) {
    if (lba >= fs->sectors) return FAT_RO_RANGE;
    return fs->read(fs->ctx, lba, fs->buf) ? FAT_RO_OK : FAT_RO_IO;
}
/* Read a directory sector through the one-sector cache. */
static fat_ro_result_t dir_sector(fat_ro_t *fs, uint32_t lba) {
    if (fs->dir_valid && fs->dir_lba == lba) return FAT_RO_OK;
    if (lba >= fs->sectors) return FAT_RO_RANGE;
    if (!fs->read(fs->ctx, lba, fs->dirbuf)) return FAT_RO_IO;
    fs->dir_lba = lba;
    fs->dir_valid = true;
    return FAT_RO_OK;
}
static bool signature(const uint8_t *p) {
    return p[510] == 0x55 && p[511] == 0xaa;
}
static bool fat_partition(uint8_t type) {
    return type == 0x04 || type == 0x06 || type == 0x0e ||
           type == 0x0b || type == 0x0c;
}
static bool valid_cluster(const fat_ro_t *fs, uint32_t c) {
    return c >= 2 && c - 2 < fs->clusters &&
           c < (fs->bits == 16 ? 0xfff0u : 0x0ffffff0u);
}
static fat_ro_result_t bpb(fat_ro_t *fs, uint32_t base, uint32_t span) {
    const uint8_t *p = fs->buf;
    uint32_t spc = p[13], reserved = le16(p+14), fats = p[16];
    uint32_t entries = le16(p+17), total = le16(p+19);
    uint32_t fatsz16 = le16(p+22), fatsz = fatsz16;
    if (!total) total = le32(p+32);
    if (!fatsz) fatsz = le32(p+36);
    if (!signature(p) || le16(p+11) != 512 || !spc || spc > 128 ||
        (spc & (spc-1)) || !reserved || !fats || fats > 2 ||
        !fatsz || !total || total > span)
        return FAT_RO_FORMAT;
    uint32_t rootsz = (entries * 32u + 511u) / 512u;
    uint64_t first = (uint64_t)reserved + (uint64_t)fats*fatsz + rootsz;
    if (first >= total) return FAT_RO_FORMAT;
    uint32_t clusters = (total-(uint32_t)first)/spc;
    if (clusters < 4085) return FAT_RO_UNSUPPORTED; /* FAT12 */
    uint8_t bits = clusters < 65525 ? 16 : 32;
    if ((uint64_t)fatsz * 512 / (bits/8) < (uint64_t)clusters+2)
        return FAT_RO_FORMAT;
    if (bits == 16 && (!entries || !fatsz16)) return FAT_RO_FORMAT;
    uint32_t root_cluster = bits == 32 ? le32(p+44) : 0;
    /* Reject reserved cluster numbers and unsupported FAT32 variants. */
    if (bits == 32 && (entries || fatsz16 || le16(p+42) ||
        (le16(p+40)&0x80) || clusters > 0x0fffffee ||
        root_cluster < 2 || root_cluster-2 >= clusters))
        return FAT_RO_FORMAT;
    fs->fat_sectors=fatsz; fs->fat_count=(uint8_t)fats;
    fs->base=base; fs->fat=base+reserved; fs->root=base+(uint32_t)first-rootsz;
    fs->data=base+(uint32_t)first; fs->clusters=clusters;
    fs->root_cluster=root_cluster; fs->root_entries=(uint16_t)entries;
    fs->spc=(uint8_t)spc; fs->bits=bits; fs->mounted=true;
    return FAT_RO_OK;
}
fat_ro_result_t fat_ro_mount(fat_ro_t *fs, fat_ro_read_sector read,
                             void *ctx, uint32_t sectors) {
    memset(fs,0,sizeof *fs);
    if (!read || !sectors) return FAT_RO_RANGE;
    fs->read=read; fs->ctx=ctx; fs->sectors=sectors;
    fat_ro_result_t r=sector(fs,0);
    if (r != FAT_RO_OK) return r;
    /* A plausible boot sector is tried first. Otherwise accept one primary
     * FAT partition from a conventional MBR; no GPT or extended volumes. */
    if ((fs->buf[0]==0xeb || fs->buf[0]==0xe9) && le16(fs->buf+11)==512)
        return bpb(fs,0,sectors);
    if (!signature(fs->buf)) return FAT_RO_FORMAT;
    uint32_t base=0, span=0;
    for (unsigned i=0;i<4;++i) {
        const uint8_t *p=fs->buf+446+16*i;
        if (!fat_partition(p[4])) continue;
        base=le32(p+8); span=le32(p+12);
        break;
    }
    if (!base || !span || base>=sectors || span>sectors-base)
        return FAT_RO_FORMAT;
    r=sector(fs,base);
    return r==FAT_RO_OK ? bpb(fs,base,span) : r;
}
static fat_ro_result_t next_cluster(fat_ro_t *fs, uint32_t c, uint32_t *next) {
    if (!valid_cluster(fs,c)) return FAT_RO_FORMAT;
    uint32_t bytes=fs->bits/8, pos=c*bytes;
    fat_ro_result_t r=sector(fs,fs->fat+pos/512);
    if (r!=FAT_RO_OK) return r;
    const uint8_t *p=fs->buf+pos%512;
    uint32_t n=fs->bits==16 ? le16(p) : le32(p)&0x0fffffff;
    uint32_t reserved=fs->bits==16 ? 0xfff0 : 0x0ffffff0;
    if (n>=reserved+8) return FAT_RO_END;
    if (n>=reserved || !valid_cluster(fs,n) || n==c) return FAT_RO_FORMAT;
    *next=n;
    return FAT_RO_OK;
}
static uint32_t cluster_lba(const fat_ro_t *fs, uint32_t c) {
    return fs->data+(c-2)*fs->spc;
}
void fat_ro_root(const fat_ro_t *fs, fat_ro_dir_t *d) {
    memset(d,0,sizeof *d);
    d->cluster=fs->root_cluster;
    d->fixed_root=fs->bits==16;
}
static bool short_name(const uint8_t *p, char *out) {
    unsigned n=0;
    for (unsigned part=0;part<2;++part) {
        unsigned start=part?8:0, end=part?11:8;
        if (!part && p[start]==' ') return false;
        if (part && p[start]!=' ') out[n++]='.';
        for (unsigned i=start;i<end && p[i]!=' ';++i) {
            if (p[i]<0x21 || p[i]>0x7e || p[i]=='/' || p[i]=='\\' ||
                p[i]=='.') return false;
            out[n++]=(char)p[i];
        }
    }
    out[n]=0;
    return n!=0;
}
fat_ro_result_t fat_ro_open_dir(const fat_ro_t *fs, const fat_ro_entry_t *e, fat_ro_dir_t *d) {
    if (!fs->mounted || !(e->attr & 0x10) || !valid_cluster(fs,e->cluster))
        return FAT_RO_FORMAT;
    memset(d,0,sizeof *d);
    d->cluster=e->cluster;
    return FAT_RO_OK;
}
fat_ro_result_t fat_ro_next(fat_ro_t *fs, fat_ro_dir_t *d, fat_ro_entry_t *e) {
    if (!fs->mounted) return FAT_RO_FORMAT;
    if (d->ended) return FAT_RO_END;
    for (;;) {
        uint32_t lba;
        if (d->fixed_root) {
            if (d->index>=fs->root_entries) break;
            lba=fs->root+d->index/16;
            d->offset=(d->index%16)*32;
        } else {
            if (d->sector>=fs->spc) {
                if (++d->steps>=fs->clusters) return FAT_RO_FORMAT;
                uint32_t next;
                fat_ro_result_t r=next_cluster(fs,d->cluster,&next);
                if (r==FAT_RO_END) break;
                if (r!=FAT_RO_OK) return r;
                d->cluster=next; d->sector=0;
            }
            if (!valid_cluster(fs,d->cluster)) return FAT_RO_FORMAT;
            lba=cluster_lba(fs,d->cluster)+d->sector;
        }
        fat_ro_result_t r=dir_sector(fs,lba);
        if (r!=FAT_RO_OK) return r;
        const uint8_t *p=fs->dirbuf+d->offset;
        ++d->index;
        d->offset+=32;
        if (d->offset==512) { d->offset=0; ++d->sector; }
        if (!p[0]) break;
        if (p[0]==0xe5 || p[0]=='.' || (p[11]&0x08)) continue;
        if (!short_name(p,e->name)) continue;
        e->attr=p[11]; e->size=le32(p+28);
        e->cluster=le16(p+26);
        if (fs->bits==32) e->cluster|=(uint32_t)(le16(p+20)&0x0fff)<<16;
        return FAT_RO_OK;
    }
    d->ended=true;
    return FAT_RO_END;
}
static unsigned fold(unsigned c) { return c>='a'&&c<='z' ? c-32 : c; }
static bool same_name(const char *a,const char *b) {
    while (*a && *b && fold((unsigned char)*a)==fold((unsigned char)*b)) {++a;++b;}
    return !*a && !*b;
}
fat_ro_result_t fat_ro_find(fat_ro_t *fs,const char *name,fat_ro_entry_t *e) {
    if (!name || !*name) return FAT_RO_RANGE;
    fat_ro_dir_t d; fat_ro_root(fs,&d);
    fat_ro_result_t r;
    while ((r=fat_ro_next(fs,&d,e))==FAT_RO_OK)
        if (same_name(name,e->name)) return FAT_RO_OK;
    return r==FAT_RO_END ? FAT_RO_NOT_FOUND : r;
}
fat_ro_result_t fat_ro_read(fat_ro_t *fs,const fat_ro_entry_t *e,
                            uint32_t offset,uint8_t *out,size_t len,size_t *got) {
    if (!got) return FAT_RO_RANGE;
    *got=0;
    if (!fs->mounted) return FAT_RO_FORMAT;
    if (e->attr&0x18) return FAT_RO_UNSUPPORTED;
    if (offset>e->size || (len && !out)) return FAT_RO_RANGE;
    if (len>e->size-offset) len=e->size-offset;
    if (!len) return FAT_RO_OK;
    uint32_t cluster_bytes=(uint32_t)fs->spc*512, c=e->cluster;
    if ((uint64_t)e->size>(uint64_t)fs->clusters*cluster_bytes)
        return FAT_RO_FORMAT;
    if (!valid_cluster(fs,c)) return FAT_RO_FORMAT;
    uint32_t skip=offset/cluster_bytes, inside=offset%cluster_bytes, steps=0;
    while (skip--) {
        fat_ro_result_t r=next_cluster(fs,c,&c);
        if (r!=FAT_RO_OK) return r==FAT_RO_END?FAT_RO_FORMAT:r;
        ++steps;
    }
    while (len) {
        fat_ro_result_t r=sector(fs,cluster_lba(fs,c)+inside/512);
        if (r!=FAT_RO_OK) return r;
        size_t n=512-inside%512;
        if (n>len) n=len;
        memcpy(out+*got,fs->buf+inside%512,n);
        *got+=n; len-=n; inside+=(uint32_t)n;
        if (len && inside==cluster_bytes) {
            if (++steps>=fs->clusters) return FAT_RO_FORMAT;
            r=next_cluster(fs,c,&c);
            if (r!=FAT_RO_OK) return r==FAT_RO_END?FAT_RO_FORMAT:r;
            inside=0;
        }
    }
    return FAT_RO_OK;
}
