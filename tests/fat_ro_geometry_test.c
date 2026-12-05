/* Geometry test for the read-only FAT reader: a real-world FAT32 volume.
 *
 * The physical drive the owner mounted reports 7,825,400 sectors. A volume
 * that size is normally formatted with 4 KiB clusters (8 sectors), which
 * means ~977,000 clusters, a multi-megabyte FAT, and a root directory that
 * spans several clusters. The existing fixtures use one-sector clusters and
 * a few dozen entries, so none of that arithmetic was covered.
 *
 * Sectors are synthesised on demand instead of being stored, so the test
 * exercises the real geometry without allocating 4 GiB.
 */
#include "../firmware/common/fat_ro.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define SPARSE_SECTORS 7825400u  /* matches the owner's drive */
#define RESERVED 32u
#define FAT_SECTORS 7800u        /* 998,400 FAT32 entries */
#define SPC 8u                   /* 4 KiB clusters */
#define DATA_START (RESERVED + FAT_SECTORS)
#define CLUSTERS ((SPARSE_SECTORS - DATA_START) / SPC)

#define ROOT_CLUSTER 2u
#define ROOT_CHAIN_END 3u        /* root spans clusters 2 and 3 */
#define FILE_FIRST 10u
#define FILE_MIDDLE 200u
#define FILE_LAST 11u
#define FILE_CLUSTERS 3u
#define CLUSTER_BYTES (SPC * 512u)
#define FILE_SIZE (FILE_CLUSTERS * CLUSTER_BYTES)

static unsigned reads;

static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) { put16(p, (uint16_t)v); put16(p + 2, (uint16_t)(v >> 16)); }

/* FAT entry for a cluster, or 0 for free. The reader only asks for chains it
 * walks, but returning a coherent map keeps the fixture honest. */
static uint32_t fat_value(uint32_t cluster)
{
    if (cluster == 0)
        return 0x0FFFFFF8u;
    if (cluster == 1)
        return 0x0FFFFFFFu;
    if (cluster == ROOT_CLUSTER)
        return ROOT_CHAIN_END;
    if (cluster == ROOT_CHAIN_END)
        return 0x0FFFFFFFu;
    if (cluster == FILE_FIRST)
        return FILE_MIDDLE;
    if (cluster == FILE_MIDDLE)
        return FILE_LAST;
    if (cluster == FILE_LAST)
        return 0x0FFFFFFFu;
    return 0;
}

static void dir_entry(uint8_t *p, const char *name11, uint8_t attr,
                      uint32_t cluster, uint32_t size)
{
    memcpy(p, name11, 11);
    p[11] = attr;
    put16(p + 20, (uint16_t)(cluster >> 16));
    put16(p + 26, (uint16_t)cluster);
    put32(p + 28, size);
}

/* 20 entries: the target file sits at index 17, in the second root cluster,
 * so a correct reader must follow the root chain to find it. */
static void root_entry(uint8_t *p, unsigned index)
{
    if (index == 0)
    {
        dir_entry(p, "VOLUME     ", 0x08, 0, 0);
        return;
    }
    if (index == 17)
    {
        dir_entry(p, "BIG     DAT", 0x20, FILE_FIRST, FILE_SIZE);
        return;
    }
    if (index >= 20)
        return; /* end of directory */
    char name[11];
    memcpy(name, "FILE    TXT", 11);
    name[4] = (char)('0' + index / 10);
    name[5] = (char)('0' + index % 10);
    dir_entry(p, name, 0x20, 0, index);
}

static uint8_t pattern(uint32_t cluster, uint32_t inside)
{
    switch (cluster)
    {
    case FILE_FIRST: return (uint8_t)('A' + (inside >> 12));
    case FILE_MIDDLE: return (uint8_t)('M' + (inside >> 12));
    default: return (uint8_t)('Z' - (inside >> 12));
    }
}

static bool read_sector(void *ctx, uint32_t lba, uint8_t *out)
{
    (void)ctx;
    ++reads;
    if (lba >= SPARSE_SECTORS)
        return false;
    memset(out, 0, 512);
    if (lba == 0)
    {
        out[0] = 0xEB;
        put16(out + 11, 512);
        out[13] = SPC;
        put16(out + 14, RESERVED);
        out[16] = 1;
        put16(out + 17, 0);              /* no fixed root on FAT32 */
        put16(out + 19, 0);
        put32(out + 32, SPARSE_SECTORS); /* 32-bit sector count */
        put32(out + 36, FAT_SECTORS);
        put32(out + 44, ROOT_CLUSTER);
        out[510] = 0x55;
        out[511] = 0xAA;
        return true;
    }
    if (lba < DATA_START)
    {
        uint32_t first = (lba - RESERVED) * 128u; /* entries per sector */
        for (uint32_t i = 0; i < 128 && first + i < CLUSTERS + 2u; ++i)
            put32(out + 4 * i, fat_value(first + i));
        return true;
    }
    uint32_t cluster = 2u + (lba - DATA_START) / SPC;
    uint32_t sector_in_cluster = (lba - DATA_START) % SPC;
    if (cluster == ROOT_CLUSTER || cluster == ROOT_CHAIN_END)
    {
        unsigned base = (cluster - ROOT_CLUSTER) * (SPC * 16u);
        for (unsigned i = 0; i < 16; ++i)
            root_entry(out + 32 * i, base + sector_in_cluster * 16u + i);
        return true;
    }
    if (cluster == FILE_FIRST || cluster == FILE_MIDDLE || cluster == FILE_LAST)
    {
        for (unsigned i = 0; i < 512; ++i)
            out[i] = pattern(cluster, sector_in_cluster * 512u + i);
        return true;
    }
    return true; /* free space reads as zero */
}

int main(void)
{
    fat_ro_t fs;
    fat_ro_entry_t entry;
    fat_ro_dir_t dir;
    uint8_t buffer[512];
    size_t got = 0;

    assert(fat_ro_mount(&fs, read_sector, NULL, SPARSE_SECTORS) == FAT_RO_OK);
    assert(fs.bits == 32);
    assert(fs.spc == SPC);
    assert(fs.root_cluster == ROOT_CLUSTER);
    assert(fs.clusters == CLUSTERS);
    printf("PASS mount: sector count %u, %u clusters of %u bytes\n",
           (unsigned)fs.sectors, (unsigned)fs.clusters, (unsigned)CLUSTER_BYTES);

    /* The root chain spans two clusters; the reader must walk it. */
    fat_ro_root(&fs, &dir);
    unsigned seen = 0;
    bool found_big = false;
    fat_ro_result_t result;
    while ((result = fat_ro_next(&fs, &dir, &entry)) == FAT_RO_OK)
    {
        ++seen;
        if (!strcmp(entry.name, "BIG.DAT"))
        {
            found_big = true;
            assert(entry.size == FILE_SIZE);
            assert(entry.cluster == FILE_FIRST);
        }
    }
    assert(result == FAT_RO_END);
    assert(seen == 19); /* entries 0..18, zero padding ends the list */
    assert(found_big);
    printf("PASS root directory spans clusters: %u entries, target in the second\n",
           seen);

    /* Random access inside a fragmented file across cluster boundaries. */
    assert(fat_ro_find(&fs, "big.dat", &entry) == FAT_RO_OK);
    assert(fat_ro_read(&fs, &entry, 0, buffer, sizeof buffer, &got) == FAT_RO_OK);
    assert(got == 512);
    for (unsigned i = 0; i < 512; ++i)
        assert(buffer[i] == pattern(FILE_FIRST, i));

    /* 4000 + 200 crosses from the first cluster into the middle one. */
    assert(fat_ro_read(&fs, &entry, 4000, buffer, 200, &got) == FAT_RO_OK);
    assert(got == 200);
    for (unsigned i = 0; i < 200; ++i)
    {
        uint32_t offset = 4000 + i;
        uint32_t cluster = offset < CLUSTER_BYTES ? FILE_FIRST
                         : offset < 2 * CLUSTER_BYTES ? FILE_MIDDLE
                         : FILE_LAST;
        uint32_t inside = offset % CLUSTER_BYTES;
        assert(buffer[i] == pattern(cluster, inside));
    }

    /* Whole-file read, exactly to the end, then one byte past it. */
    uint8_t whole[CLUSTER_BYTES];
    size_t total = 0;
    for (uint32_t offset = 0; offset < FILE_SIZE; offset += sizeof whole)
    {
        assert(fat_ro_read(&fs, &entry, offset, whole, sizeof whole, &got) == FAT_RO_OK);
        total += got;
    }
    assert(total == FILE_SIZE);
    /* Exactly at the end is an empty read, one byte past is a range error. */
    assert(fat_ro_read(&fs, &entry, FILE_SIZE, buffer, 1, &got) == FAT_RO_OK && got == 0);
    assert(fat_ro_read(&fs, &entry, FILE_SIZE + 1, buffer, 1, &got) == FAT_RO_RANGE);
    printf("PASS fragmented read across %u clusters, %u bytes total\n",
           (unsigned)FILE_CLUSTERS, (unsigned)total);

    /* Mounting must not have read the whole volume. */
    assert(reads < 100);
    printf("PASS %u sector reads for mount, listing and reads\n", reads);
    puts("fat_ro geometry tests passed");
    return 0;
}
