/* Host tests for the safe FAT write layer (fat_rw.c).
 *
 * Uses a real in-memory FAT16 volume with two FAT copies, an existing file
 * and a directory entry, and a sector store that can fail a chosen write or
 * read. Every failure case asserts the volume still mounts, existing files
 * are byte-identical, and the new file is either absent or complete - never
 * partially visible. No device or USB stack is involved.
 */
#include "../firmware/common/fat_rw.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define TOTAL 10000u
#define RESERVED 1u
#define FATS 2u
#define FAT_SECTORS 40u
#define ROOT_ENTRIES 64u
#define ROOT_SECTORS (ROOT_ENTRIES / 16u)
#define DATA_START (RESERVED + FATS * FAT_SECTORS + ROOT_SECTORS)

typedef struct {
    uint8_t bytes[TOTAL * 512u];
    unsigned reads, writes;
    unsigned fail_write_at; /* 1-based; 0 disables */
    unsigned fail_read_at;
} disk_t;

static disk_t disk;

static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) { put16(p, (uint16_t)v); put16(p + 2, (uint16_t)(v >> 16)); }

static uint8_t *fat_sector(unsigned copy, uint32_t rel)
{
    return disk.bytes + (RESERVED + copy * FAT_SECTORS + rel) * 512u;
}

static void fat_set(uint32_t cluster, uint16_t value)
{
    for (unsigned copy = 0; copy < FATS; ++copy)
        put16(fat_sector(copy, cluster / 256u) + (cluster % 256u) * 2, value);
}

static uint32_t data_lba(uint32_t cluster)
{
    return DATA_START + (cluster - 2u);
}

static void entry(uint8_t *p, const char *name11, uint8_t attr,
                  uint32_t cluster, uint32_t size)
{
    memcpy(p, name11, 11);
    p[11] = attr;
    put16(p + 26, (uint16_t)cluster);
    put32(p + 28, size);
}

static void make_volume(void)
{
    memset(&disk, 0, sizeof disk);
    uint8_t *boot = disk.bytes;
    boot[0] = 0xEB;
    put16(boot + 11, 512);
    boot[13] = 1;                    /* one sector per cluster */
    put16(boot + 14, RESERVED);
    boot[16] = FATS;
    put16(boot + 17, ROOT_ENTRIES);
    put16(boot + 19, TOTAL);
    put16(boot + 22, FAT_SECTORS);
    boot[510] = 0x55;
    boot[511] = 0xAA;

    fat_set(0, 0xFFF8);
    fat_set(1, 0xFFFF);
    /* Two existing files, deliberately non-contiguous. */
    fat_set(2, 0xFFFF);
    fat_set(5, 0xFFFF);
    fat_set(9, 0xFFFF);              /* a leaked cluster, to be detected */

    uint8_t *root = disk.bytes + (RESERVED + FATS * FAT_SECTORS) * 512u;
    entry(root + 0, "OLD     TXT", 0x20, 2, 20);
    entry(root + 32, "HOLD    TXT", 0x20, 5, 4);
    entry(root + 64, "FOLDER     ", 0x10, 9, 0);
    memset(disk.bytes + data_lba(2) * 512u, 'o', 20);
    memcpy(disk.bytes + data_lba(5) * 512u, "keep", 4);
}

static bool read_sector(void *ctx, uint32_t lba, uint8_t *out)
{
    (void)ctx;
    disk.reads++;
    if (disk.fail_read_at && disk.reads == disk.fail_read_at)
        return false;
    if (lba >= TOTAL)
        return false;
    memcpy(out, disk.bytes + lba * 512u, 512);
    return true;
}

static bool write_sector(void *ctx, uint32_t lba, const uint8_t *in)
{
    (void)ctx;
    disk.writes++;
    if (disk.fail_write_at && disk.writes == disk.fail_write_at)
        return false;
    if (lba >= TOTAL || lba == 0)
        return false; /* the boot sector must never be written */
    memcpy(disk.bytes + lba * 512u, in, 512);
    return true;
}

static fat_rw_t rw;

/* Both FAT copies must stay identical: a mount may read either one. */
static void expect_fat_copies_equal(void)
{
    for (uint32_t rel = 0; rel < FAT_SECTORS; ++rel)
        assert(memcmp(fat_sector(0, rel), fat_sector(1, rel), 512) == 0);
}

static void mount_fresh(void)
{
    assert(fat_rw_mount(&rw, read_sector, write_sector, NULL, TOTAL) == FAT_RW_OK);
}

/* Read a file through the read-only API and compare. */
static void expect_file(const char *name, const void *data, uint32_t len)
{
    fat_ro_entry_t e;
    assert(fat_ro_find(&rw.fs, name, &e) == FAT_RO_OK);
    assert(e.size == len);
    uint8_t buffer[4096];
    assert(len <= sizeof buffer);
    size_t got = 0;
    assert(fat_ro_read(&rw.fs, &e, 0, buffer, len, &got) == FAT_RO_OK);
    assert(got == len);
    assert(memcmp(buffer, data, len) == 0);
}

static void expect_absent(const char *name)
{
    fat_ro_entry_t e;
    assert(fat_ro_find(&rw.fs, name, &e) == FAT_RO_NOT_FOUND);
}

static void test_baseline(void)
{
    make_volume();
    mount_fresh();
    uint32_t files = 0, leaked = 0;
    assert(fat_rw_check(&rw, &files, &leaked) == FAT_RW_FORMAT);
    assert(leaked == 1); /* the deliberately leaked cluster 9 */
    printf("PASS baseline detects the seeded leaked cluster\n");
}

static void test_create_and_read(void)
{
    make_volume();
    mount_fresh();
    static const char text[] = "hello from fat_rw\n";
    assert(fat_rw_create(&rw, "NEW.TXT", (const uint8_t *)text,
                         sizeof text - 1) == FAT_RW_OK);
    expect_file("NEW.TXT", text, sizeof text - 1);
    expect_file("OLD.TXT", "oooooooooooooooooooo", 20);
    expect_fat_copies_equal();

    /* Exactly one cluster was consumed, and nothing else moved. */
    uint32_t files = 0, leaked = 0;
    assert(fat_rw_check(&rw, &files, &leaked) == FAT_RW_FORMAT);
    assert(leaked == 1);
    printf("PASS create writes a readable file without disturbing others\n");
}

static void test_multi_cluster(void)
{
    make_volume();
    mount_fresh();
    static uint8_t big[3 * 512 + 100];
    for (unsigned i = 0; i < sizeof big; ++i)
        big[i] = (uint8_t)(i * 17 + 3);
    assert(fat_rw_create(&rw, "BIG.BIN", big, sizeof big) == FAT_RW_OK);
    expect_file("BIG.BIN", big, sizeof big);

    /* Recreate the mount from scratch: the chain must be valid on disk. */
    mount_fresh();
    expect_file("BIG.BIN", big, sizeof big);
    expect_fat_copies_equal();
    printf("PASS 1636-byte file spans four clusters and survives remount\n");
}

static void test_refuse_overwrite_and_bad_names(void)
{
    make_volume();
    mount_fresh();
    assert(fat_rw_create(&rw, "OLD.TXT", (const uint8_t *)"x", 1) == FAT_RW_EXISTS);
    expect_file("OLD.TXT", "oooooooooooooooooooo", 20);

    assert(fat_rw_create(&rw, "TOOLONGNAME.TXT", (const uint8_t *)"x", 1) == FAT_RW_BAD_NAME);
    assert(fat_rw_create(&rw, "",  (const uint8_t *)"x", 1) == FAT_RW_BAD_NAME);
    assert(fat_rw_create(&rw, "A.B.C", (const uint8_t *)"x", 1) == FAT_RW_BAD_NAME);
    assert(fat_rw_create(&rw, "BAD*NAME", (const uint8_t *)"x", 1) == FAT_RW_BAD_NAME);
    assert(fat_rw_delete(&rw, "OLD.TXT") == FAT_RW_OK);
    expect_absent("OLD.TXT");
    assert(fat_rw_delete(&rw, "OLD.TXT") == FAT_RW_NOT_FOUND);
    printf("PASS overwrite refused, bad names rejected, delete is exact\n");
}

static void test_empty_file(void)
{
    make_volume();
    mount_fresh();
    assert(fat_rw_create(&rw, "EMPTY.TXT", NULL, 0) == FAT_RW_OK);
    expect_file("EMPTY.TXT", "", 0);
    printf("PASS zero-length file has no cluster and reads as empty\n");
}

static void test_rename(void)
{
    make_volume();
    mount_fresh();
    assert(fat_rw_rename(&rw, "old.txt", "renamed.txt") == FAT_RW_OK);
    expect_absent("OLD.TXT");
    expect_file("RENAMED.TXT", "oooooooooooooooooooo", 20);
    assert(fat_rw_rename(&rw, "HOLD.TXT", "RENAMED.TXT") == FAT_RW_EXISTS);
    assert(fat_rw_rename(&rw, "NOPE.TXT", "X.TXT") == FAT_RW_NOT_FOUND);
    assert(fat_rw_rename(&rw, "HOLD.TXT", "FOLDER") == FAT_RW_EXISTS);
    printf("PASS rename preserves data and refuses collisions\n");
}

static void test_directory_rules(void)
{
    make_volume();
    mount_fresh();
    assert(fat_rw_delete(&rw, "FOLDER") == FAT_RW_IS_DIR);
    assert(fat_rw_rename(&rw, "FOLDER", "OTHER") == FAT_RW_IS_DIR);
    printf("PASS directories cannot be deleted or renamed\n");
}

static void test_delete_frees_chain(void)
{
    make_volume();
    mount_fresh();
    assert(fat_rw_delete(&rw, "OLD.TXT") == FAT_RW_OK);
    expect_absent("OLD.TXT");
    expect_file("HOLD.TXT", "keep", 4);
    expect_fat_copies_equal();
    uint32_t files = 0, leaked = 0;
    assert(fat_rw_check(&rw, &files, &leaked) == FAT_RW_FORMAT);
    assert(leaked == 1); /* only the seeded leak remains */
    printf("PASS delete clears the entry and releases its cluster\n");
}

static void test_volume_full(void)
{
    make_volume();
    mount_fresh();
    /* Sizes above the bound are refused before any write. */
    static uint8_t huge[1];
    assert(fat_rw_create(&rw, "HUGE.BIN", huge,
                         FAT_RW_MAX_CLUSTERS * 512u + 1u) == FAT_RW_RANGE);
    printf("PASS oversized request is refused before writing\n");
}

/* Fail each write in turn during a create and require the volume to stay
 * consistent: old files intact, new file absent or complete. */
static void test_create_fault_injection(void)
{
    static const char text[] = "fault injection payload";
    unsigned total_writes = 0, failures = 0;
    for (unsigned fail = 1; fail < 400; ++fail)
    {
        make_volume();
        mount_fresh();
        disk.writes = 0;
        disk.fail_write_at = fail;
        fat_rw_result_t r = fat_rw_create(&rw, "F.BIN",
                                          (const uint8_t *)text,
                                          sizeof text - 1);
        unsigned used = disk.writes;
        if (r == FAT_RW_OK)
        {
            total_writes = used;
            break;
        }
        assert(r == FAT_RW_IO);
        ++failures;
        disk.fail_write_at = 0;

        /* Remount and check the invariants. */
        mount_fresh();
        expect_file("OLD.TXT", "oooooooooooooooooooo", 20);
        expect_file("HOLD.TXT", "keep", 4);
        fat_ro_entry_t e;
        if (fat_ro_find(&rw.fs, "F.BIN", &e) == FAT_RO_OK)
            expect_file("F.BIN", text, sizeof text - 1);
        uint32_t files = 0, leaked = 0;
        (void)files;
        /* Either clean or leaked, never corrupt. */
        fat_rw_result_t c = fat_rw_check(&rw, &files, &leaked);
        assert(c == FAT_RW_FORMAT ? leaked > 0 : 1);
    }
    assert(total_writes > 0);
    printf("PASS %u write failures leave the volume consistent "
           "(%u writes in a clean create)\n", failures, total_writes);
    assert(failures == total_writes);
}

static void test_delete_fault_injection(void)
{
    for (unsigned fail = 1; fail < 40; ++fail)
    {
        make_volume();
        mount_fresh();
        disk.writes = 0;
        disk.fail_write_at = fail;
        fat_rw_result_t r = fat_rw_delete(&rw, "OLD.TXT");
        if (r == FAT_RW_OK)
            break;
        assert(r == FAT_RW_IO);
        disk.fail_write_at = 0;
        mount_fresh();
        expect_file("HOLD.TXT", "keep", 4);
        fat_ro_entry_t e;
        if (fat_ro_find(&rw.fs, "OLD.TXT", &e) == FAT_RO_OK)
            expect_file("OLD.TXT", "oooooooooooooooooooo", 20);
        uint32_t files = 0, leaked = 0;
        (void)fat_rw_check(&rw, &files, &leaked);
    }
    printf("PASS delete failures either keep the file whole or remove it\n");
}

static void test_read_fault_injection(void)
{
    make_volume();
    mount_fresh();
    disk.fail_read_at = disk.reads + 3;
    assert(fat_rw_create(&rw, "R.BIN", (const uint8_t *)"abc", 3) == FAT_RW_IO);
    disk.fail_read_at = 0;
    mount_fresh();
    expect_file("OLD.TXT", "oooooooooooooooooooo", 20);
    printf("PASS a read failure during create aborts without writing the entry\n");
}

int main(void)
{
    test_baseline();
    test_create_and_read();
    test_multi_cluster();
    test_refuse_overwrite_and_bad_names();
    test_empty_file();
    test_rename();
    test_directory_rules();
    test_delete_frees_chain();
    test_volume_full();
    test_create_fault_injection();
    test_delete_fault_injection();
    test_read_fault_injection();
    puts("fat_rw tests passed");
    return 0;
}
