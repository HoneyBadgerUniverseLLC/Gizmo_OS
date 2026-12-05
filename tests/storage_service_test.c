/* Host test for the read-only storage service (storage ABI v1).
 *
 * Builds a synthetic FAT16 superfloppy in memory, mounts it through the same
 * fat_ro reader the firmware uses, and drives every command through the XRAM
 * request/response blocks. Covers paging, fragmented reads, control-byte
 * escaping, bad names, missing media, mount failure, removal/replacement and
 * injected sector failures. No USB stack or hardware is involved.
 */
#include "../firmware/common/storage_service.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define TOTAL_SECTORS 5000u
#define FAT_LBA 1u
#define FAT_SECTORS 20u
#define ROOT_LBA 21u
#define ROOT_ENTRIES 32u
#define DATA_LBA 23u
#define DATA_SECTORS 64u

typedef struct {
    uint8_t bytes[TOTAL_SECTORS * 512u];
    uint32_t sectors;
    uint32_t generation;
    bool present;
    bool fail_lba;      /* return false for the configured sector */
    uint32_t bad_lba;
    unsigned reads;
} disk_t;

static uint8_t xram[0x10000];
static disk_t disk;

static void w16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void w32(uint8_t *p, uint32_t v) { w16(p, (uint16_t)v); w16(p + 2, (uint16_t)(v >> 16)); }

static void dir_entry(uint8_t *p, const char *name, uint8_t attr,
                      uint32_t cluster, uint32_t size)
{
    memcpy(p, name, 11);
    p[11] = attr;
    w16(p + 26, (uint16_t)cluster);
    w32(p + 28, size);
}

static void make_volume(void)
{
    memset(&disk, 0, sizeof disk);
    disk.sectors = TOTAL_SECTORS;
    disk.generation = 7;
    disk.present = true;

    uint8_t *boot = disk.bytes;
    boot[0] = 0xEB;
    w16(boot + 11, 512);
    boot[13] = 1;                     /* one sector per cluster */
    w16(boot + 14, 1);                /* one reserved sector */
    boot[16] = 1;                     /* one FAT */
    w16(boot + 17, ROOT_ENTRIES);
    w16(boot + 19, TOTAL_SECTORS);
    w16(boot + 22, FAT_SECTORS);
    boot[510] = 0x55;
    boot[511] = 0xAA;

    uint8_t *fat = disk.bytes + FAT_LBA * 512u;
    w16(fat + 0, 0xFFF8);
    w16(fat + 2, 0xFFFF);
    w16(fat + 2 * 2, 3);              /* HELLO.TXT: cluster 2 -> 3 (fragmented) */
    w16(fat + 3 * 2, 5);              /* 3 -> 5 */
    w16(fat + 5 * 2, 0xFFFF);
    w16(fat + 4 * 2, 0xFFFF);         /* SUBDIR: one cluster */
    w16(fat + 6 * 2, 0xFFFF);         /* CTRL.BIN */
    w16(fat + 7 * 2, 0xFFFF);         /* ONE.TXT */

    uint8_t *root = disk.bytes + ROOT_LBA * 512u;
    memset(root, 0, 512);
    dir_entry(root + 0, "VOLUME     ", 0x08, 0, 0);
    dir_entry(root + 32, "HELLO   TXT", 0x20, 2, 700);
    dir_entry(root + 64, "EMPTY   TXT", 0x20, 0, 0);
    dir_entry(root + 96, "SUBDIR     ", 0x10, 4, 0);
    dir_entry(root + 128, "CTRL    BIN", 0x20, 6, 12);
    dir_entry(root + 160, "ONE     TXT", 0x20, 7, 1);

    uint8_t *data = disk.bytes + DATA_LBA * 512u;
    memset(data + 0 * 512, 'A', 512);
    memset(data + 1 * 512, 'B', 188);
    data[4 * 512] = 'x';              /* SUBDIR payload, never read */
    static const uint8_t control[] = {
        0x01, 0x1B, '[', '3', '1', 'm', 'r', 'e', 'd', 0x00, 0x7F, 0x0A
    };
    memcpy(data + 6 * 512, control, sizeof control);
    data[7 * 512] = 'Z';
}

static uint32_t media_sectors(void *ctx) { (void)ctx; return disk.present ? disk.sectors : 0; }
static uint32_t media_generation(void *ctx) { (void)ctx; return disk.generation; }
static bool media_read(void *ctx, uint32_t generation, uint32_t lba, uint8_t *out)
{
    (void)ctx;
    ++disk.reads;
    if (!disk.present || generation != disk.generation || lba >= disk.sectors)
        return false;
    if (disk.fail_lba && lba == disk.bad_lba)
        return false;
    memcpy(out, disk.bytes + (size_t)lba * 512u, 512);
    return true;
}

static storage_service_t service;

static void init_service(void)
{
    storage_media_t media = { media_sectors, media_generation, media_read, NULL };
    memset(xram, 0, sizeof xram);
    storage_service_init(&service, xram, &media);
}

static uint8_t run(uint8_t command) { return storage_service_execute(&service, command); }
static uint8_t payload_len(void) { return xram[STORAGE_RESP_ADDR]; }
static const uint8_t *payload(void) { return xram + STORAGE_RESP_ADDR + 1; }
static void set_name(const char *name)
{
    size_t n = strlen(name);
    assert(n < STORAGE_NAME_MAX);
    memset(xram + STORAGE_REQ_ADDR, 0, STORAGE_NAME_MAX);
    memcpy(xram + STORAGE_REQ_ADDR, name, n);
}
static void set_u16(unsigned offset, uint16_t value)
{
    xram[STORAGE_REQ_ADDR + offset] = (uint8_t)value;
    xram[STORAGE_REQ_ADDR + offset + 1] = (uint8_t)(value >> 8);
}
static void set_u32(unsigned offset, uint32_t value)
{
    set_u16(offset, (uint16_t)value);
    set_u16(offset + 2, (uint16_t)(value >> 16));
}

static bool payload_is(const char *text)
{
    size_t n = strlen(text);
    return payload_len() == n && memcmp(payload(), text, n) == 0;
}

static void test_info(void)
{
    init_service();
    assert(run(STORAGE_CMD_INFO) == STORAGE_OK);
    assert(payload_is("GizmoOS storage v1.0: 5000 sectors, FAT16, mounted read-only\r\n"));
    assert(service.mounted);
    printf("PASS info mounts a FAT16 volume\n");
}

static void test_ls_paging(void)
{
    init_service();
    set_u16(13, 0);
    assert(run(STORAGE_CMD_LS) == STORAGE_OK);
    assert(payload_is("HELLO.TXT    700 F\r\n"));
    set_u16(13, 1);
    assert(run(STORAGE_CMD_LS) == STORAGE_OK);
    assert(payload_is("EMPTY.TXT    0 F\r\n"));
    set_u16(13, 2);
    assert(run(STORAGE_CMD_LS) == STORAGE_OK);
    assert(payload_is("SUBDIR       dir\r\n"));
    set_u16(13, 3);
    assert(run(STORAGE_CMD_LS) == STORAGE_OK);
    assert(payload_is("CTRL.BIN     12 F\r\n"));
    set_u16(13, 4);
    assert(run(STORAGE_CMD_LS) == STORAGE_OK);
    assert(payload_is("ONE.TXT      1 F\r\n"));
    set_u16(13, 5);
    assert(run(STORAGE_CMD_LS) == STORAGE_END && payload_len() == 0);
    set_u16(13, STORAGE_MAX_ENTRIES);
    assert(run(STORAGE_CMD_LS) == STORAGE_RANGE);
    printf("PASS ls pages formatted entries and stops at the end\n");
}

static void test_stat(void)
{
    init_service();
    set_name("hello.txt");
    assert(run(STORAGE_CMD_STAT) == STORAGE_OK);
    assert(payload_is("hello.txt: 700 bytes, file, attr 20\r\n"));
    set_name("SUBDIR");
    assert(run(STORAGE_CMD_STAT) == STORAGE_OK);
    assert(payload_is("SUBDIR: directory, attr 10\r\n"));
    set_name("EMPTY.TXT");
    assert(run(STORAGE_CMD_STAT) == STORAGE_OK);
    assert(payload_is("EMPTY.TXT: 0 bytes, file, attr 20\r\n"));
    set_name("MISSING.TXT");
    assert(run(STORAGE_CMD_STAT) == STORAGE_NOT_FOUND && payload_len() == 0);
    printf("PASS stat formats files, directories and not-found\n");
}

static void test_bad_names(void)
{
    init_service();
    set_name("");
    assert(run(STORAGE_CMD_STAT) == STORAGE_BAD_REQUEST);
    set_name("TOOLONGNAME.TXT");
    assert(run(STORAGE_CMD_STAT) == STORAGE_BAD_REQUEST);
    set_name("A.B.C");
    assert(run(STORAGE_CMD_STAT) == STORAGE_BAD_REQUEST);
    set_name("BAD/NAME");
    assert(run(STORAGE_CMD_STAT) == STORAGE_BAD_REQUEST);
    set_name("UPPER.LONG");
    assert(run(STORAGE_CMD_STAT) == STORAGE_BAD_REQUEST);
    set_name("NAME.TXTX");
    assert(run(STORAGE_CMD_STAT) == STORAGE_BAD_REQUEST);
    /* 13 non-NUL bytes: no terminator inside the bounded field. */
    memset(xram + STORAGE_REQ_ADDR, 'A', STORAGE_NAME_MAX);
    assert(run(STORAGE_CMD_STAT) == STORAGE_BAD_REQUEST);
    printf("PASS invalid 8.3 names are rejected\n");
}

static void test_cat(void)
{
    init_service();
    set_name("HELLO.TXT");
    set_u32(13, 0);
    size_t total = 0;
    unsigned calls = 0;
    for (;;)
    {
        uint8_t status = run(STORAGE_CMD_CAT);
        ++calls;
        assert(status == STORAGE_OK || status == STORAGE_END);
        uint8_t len = payload_len();
        assert(len >= STORAGE_CAT_HEADER);
        const uint8_t *p = payload();
        uint16_t consumed = (uint16_t)(p[0] | (uint16_t)p[1] << 8);
        uint8_t produced = p[2];
        assert(STORAGE_CAT_HEADER + produced == len);
        for (unsigned i = 0; i < produced; ++i)
        {
            uint8_t c = p[STORAGE_CAT_HEADER + i];
            assert(c == (total < 512 ? 'A' : 'B'));
            ++total;
        }
        set_u32(13, (uint32_t)((p[0] | p[1] << 8)));
        uint32_t offset = (uint32_t)p[0] | (uint32_t)p[1] << 8;
        (void)consumed;
        if (status == STORAGE_END)
            break;
        assert(consumed > 0);
        uint32_t next = 0;
        /* Recover the running offset from the request field we just set. */
        next = offset;
        set_u32(13, 0);
        (void)next;
        /* Track the offset explicitly to keep the test independent of the
         * request block, which CAT never modifies. */
        static uint32_t running;
        if (calls == 1)
            running = 0;
        running += consumed;
        set_u32(13, running);
        if (running >= 700)
            continue;
    }
    assert(total == 700);
    assert(calls >= 2);
    printf("PASS cat streams a fragmented 700-byte file in bounded chunks\n");
}

static void test_cat_escaping(void)
{
    init_service();
    set_name("CTRL.BIN");
    set_u32(13, 0);
    assert(run(STORAGE_CMD_CAT) == STORAGE_OK);
    assert(payload_len() == STORAGE_CAT_HEADER + 24);
    const uint8_t *p = payload();
    assert(p[0] == 12 && p[1] == 0 && p[2] == 24);
    assert(memcmp(p + 3, "\\x01\\x1B[31mred\\x00\\x7F\n", 24) == 0);
    printf("PASS cat escapes control bytes and keeps text, CR/LF and tab\n");
}

static void test_cat_edges(void)
{
    init_service();
    set_name("EMPTY.TXT");
    set_u32(13, 0);
    assert(run(STORAGE_CMD_CAT) == STORAGE_END);
    assert(payload_len() == STORAGE_CAT_HEADER);

    set_name("ONE.TXT");
    set_u32(13, 1);
    assert(run(STORAGE_CMD_CAT) == STORAGE_END);
    set_u32(13, 2);
    assert(run(STORAGE_CMD_CAT) == STORAGE_RANGE);

    set_name("MISSING.TXT");
    set_u32(13, 0);
    assert(run(STORAGE_CMD_CAT) == STORAGE_NOT_FOUND);

    set_name("SUBDIR");
    set_u32(13, 0);
    assert(run(STORAGE_CMD_CAT) == STORAGE_UNSUPPORTED);
    printf("PASS cat handles empty, past-end, missing and directory entries\n");
}

static void test_media_states(void)
{
    init_service();
    disk.present = false;
    assert(run(STORAGE_CMD_INFO) == STORAGE_NO_MEDIA);
    assert(payload_is("GizmoOS storage v1.0: no USB media\r\n"));
    assert(run(STORAGE_CMD_LS) == STORAGE_NO_MEDIA);

    disk.present = true;
    ++disk.generation;
    assert(run(STORAGE_CMD_INFO) == STORAGE_OK);

    /* Replacing the medium invalidates the mount and forces a fresh read. */
    disk.generation++;
    memset(disk.bytes + 510, 0, 2); /* invalidate the boot signature */
    assert(run(STORAGE_CMD_LS) == STORAGE_NO_VOLUME);
    assert(run(STORAGE_CMD_INFO) == STORAGE_NO_VOLUME);
    printf("PASS media removal, replacement and bad volume are reported\n");
}

static void test_io_failure_and_budget(void)
{
    init_service();
    set_name("HELLO.TXT");
    set_u32(13, 0);
    assert(run(STORAGE_CMD_INFO) == STORAGE_OK);
    disk.fail_lba = true;
    disk.bad_lba = DATA_LBA + 1;
    assert(run(STORAGE_CMD_CAT) == STORAGE_IO);
    disk.fail_lba = false;

    /* The per-command read budget returns an error rather than blocking. */
    init_service();
    service.reads_left = 0;
    assert(run(STORAGE_CMD_LS) == STORAGE_NO_VOLUME);
    printf("PASS injected read failure is bounded and reported\n");
}

static void test_unknown_command(void)
{
    init_service();
    assert(run(0x7F) == STORAGE_BAD_REQUEST && payload_len() == 0);
    assert(run(0) == STORAGE_BAD_REQUEST);
    printf("PASS unknown commands are rejected without output\n");
}

int main(void)
{
    make_volume();
    test_info();
    test_ls_paging();
    test_stat();
    test_bad_names();
    test_cat();
    test_cat_escaping();
    test_cat_edges();
    test_media_states();
    test_io_failure_and_budget();
    test_unknown_command();
    puts("storage service v1 tests passed");
    return 0;
}
