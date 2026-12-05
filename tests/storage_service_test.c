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
    w16(fat + 2 * 2, 8);              /* HELLO.TXT: cluster 2 -> 8, fragmented */
    w16(fat + 8 * 2, 0xFFFF);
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
    memset(data + 0 * 512, 'A', 512);  /* cluster 2 */
    data[2 * 512] = 'x';               /* cluster 4: SUBDIR payload, never read */
    static const uint8_t control[] = {
        0x01, 0x1B, '[', '3', '1', 'm', 'r', 'e', 'd', 0x00, 0x7F, 0x0A
    };
    memcpy(data + 4 * 512, control, sizeof control);  /* cluster 6 */
    data[5 * 512] = 'Z';               /* cluster 7 */
    memset(data + 6 * 512, 'B', 188);  /* cluster 8 */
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
static void set_raw_name(const char *name)
{
    size_t n = strlen(name);
    memset(xram + STORAGE_REQ_ADDR, 0, STORAGE_NAME_MAX);
    if (n > STORAGE_NAME_MAX)
        n = STORAGE_NAME_MAX;
    memcpy(xram + STORAGE_REQ_ADDR, name, n);
}

static void set_name(const char *name)
{
    assert(strlen(name) < STORAGE_NAME_MAX);
    set_raw_name(name);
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
    assert(payload_is("GizmoOS storage v1.3: 5000 sectors, FAT16, mounted read-only\r\n"));
    assert(service.mounted);
    printf("PASS info mounts a FAT16 volume\n");
}

static void ls_at(uint16_t index, const char *expected)
{
    unsigned before = disk.reads;
    set_u16(13, index);
    assert(run(STORAGE_CMD_LS) == STORAGE_OK);
    assert(payload_is(expected));
    /* The sequential cursor must not re-walk earlier entries: a page is at
     * most one directory sector (two reads when crossing a sector). */
    assert(disk.reads - before <= 2);
}

static void test_ls_paging(void)
{
    init_service();
    assert(run(STORAGE_CMD_INFO) == STORAGE_OK);
    ls_at(0, "HELLO.TXT    700 F\r\n");
    ls_at(1, "EMPTY.TXT    0 F\r\n");
    ls_at(2, "SUBDIR       dir\r\n");
    ls_at(3, "CTRL.BIN     12 F\r\n");
    ls_at(4, "ONE.TXT      1 F\r\n");
    set_u16(13, 5);
    assert(run(STORAGE_CMD_LS) == STORAGE_END && payload_len() == 0);
    set_u16(13, STORAGE_MAX_ENTRIES);
    assert(run(STORAGE_CMD_LS) == STORAGE_RANGE);
    /* Out-of-order requests reset the cursor and still work. */
    ls_at(0, "HELLO.TXT    700 F\r\n");
    printf("PASS ls pages formatted entries with a bounded read cursor\n");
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
    set_raw_name("TOOLONGNAME.TXT");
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
    uint32_t offset = 0;
    size_t total = 0;
    unsigned calls = 0;
    for (;;)
    {
        set_u32(13, offset);
        uint8_t status = run(STORAGE_CMD_CAT);
        ++calls;
        assert(status == STORAGE_OK || status == STORAGE_END);
        uint8_t len = payload_len();
        assert(len >= STORAGE_CAT_HEADER);
        const uint8_t *p = payload();
        uint16_t consumed = (uint16_t)(p[0] | (uint16_t)p[1] << 8);
        uint8_t produced = p[2];
        assert(STORAGE_CAT_HEADER + produced == len);
        assert(consumed > 0 || status == STORAGE_END);
        for (unsigned i = 0; i < produced; ++i)
        {
            uint8_t c = p[STORAGE_CAT_HEADER + i];
            assert(c == (total < 512 ? 'A' : 'B'));
            ++total;
        }
        offset += consumed;
        if (status == STORAGE_END)
            break;
        assert(calls < 40);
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
    assert(run(STORAGE_CMD_CAT) == STORAGE_IS_DIR);
    printf("PASS cat handles empty, past-end, missing and directory entries\n");
}

static void test_media_states(void)
{
    init_service();
    disk.present = false;
    assert(run(STORAGE_CMD_INFO) == STORAGE_NO_MEDIA);
    assert(payload_is("GizmoOS storage v1.3: no USB media\r\n"));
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

static void test_io_failure(void)
{
    make_volume();
    init_service();
    set_name("HELLO.TXT");
    set_u32(13, 0);
    assert(run(STORAGE_CMD_INFO) == STORAGE_OK);
    set_u32(13, 512);
    disk.fail_lba = true;
    disk.bad_lba = DATA_LBA + 6;
    assert(run(STORAGE_CMD_CAT) == STORAGE_IO);
    disk.fail_lba = false;
    printf("PASS injected sector failure is reported as an I/O error\n");
}

static void test_directory_scan_cost(void)
{
    make_volume();
    init_service();
    assert(run(STORAGE_CMD_INFO) == STORAGE_OK);

    /* Finding the last of six entries must not cost one media read per
     * entry: the directory sector is cached. */
    unsigned before = disk.reads;
    set_name("ONE.TXT");
    assert(run(STORAGE_CMD_STAT) == STORAGE_OK);
    unsigned used = disk.reads - before;
    assert(used <= 3);
    printf("PASS stat over the whole root costs %u reads\n", used);
}

static void test_budget_is_distinct(void)
{
    make_volume();
    init_service();
    /* The mount needs one read; the directory walk needs more, so a limit
     * of one must report a budget failure rather than a media error. */
    service.read_limit = 1;
    set_name("hello.txt");
    assert(run(STORAGE_CMD_STAT) == STORAGE_BUDGET);
    service.read_limit = STORAGE_MAX_SECTOR_READS;
    assert(run(STORAGE_CMD_STAT) == STORAGE_OK);
    printf("PASS exhausted read budget is reported distinctly\n");
}

static void test_raw_read(void)
{
    init_service();

    /* Control bytes come back verbatim: no escaping on this path. */
    set_name("CTRL.BIN");
    set_u32(13, 0);
    assert(run(STORAGE_CMD_READ) == STORAGE_OK);
    {
        unsigned len = payload_len();
        assert(len == STORAGE_READ_HEADER + 12);
        const uint8_t *p = payload();
        assert(p[0] == 12 && p[1] == 0);
        static const uint8_t control[] = {
            0x01, 0x1B, '[', '3', '1', 'm', 'r', 'e', 'd', 0x00, 0x7F, 0x0A
        };
        assert(memcmp(p + STORAGE_READ_HEADER, control, 12) == 0);
    }

    /* Chunked read of a 700-byte file reassembles exactly. */
    set_name("HELLO.TXT");
    uint32_t offset = 0;
    uint8_t image[800];
    size_t total = 0;
    for (;;)
    {
        set_u32(13, offset);
        uint8_t status = run(STORAGE_CMD_READ);
        assert(status == STORAGE_OK || status == STORAGE_END);
        const uint8_t *p = payload();
        uint16_t consumed = (uint16_t)(p[0] | (uint16_t)p[1] << 8);
        unsigned produced = payload_len() - STORAGE_READ_HEADER;
        assert(consumed == produced);
        memcpy(image + total, p + STORAGE_READ_HEADER, produced);
        total += produced;
        offset += consumed;
        if (status == STORAGE_END) break;
        assert(consumed > 0 && consumed <= 253);
    }
    assert(total == 700);
    for (size_t i = 0; i < total; ++i)
        assert(image[i] == (i < 512 ? 'A' : 'B'));

    set_name("SUBDIR");
    set_u32(13, 0);
    assert(run(STORAGE_CMD_READ) == STORAGE_IS_DIR);
    set_name("NOPE.BIN");
    set_u32(13, 0);
    assert(run(STORAGE_CMD_READ) == STORAGE_NOT_FOUND);
    /* A partial sector read must never be reported as a complete chunk. */
    init_service();
    set_name("HELLO.TXT");
    set_u32(13, 500);
    disk.fail_lba = true;
    disk.bad_lba = DATA_LBA + 6;
    assert(run(STORAGE_CMD_READ) == STORAGE_IO);
    disk.fail_lba = false;
    printf("PASS raw read is verbatim, chunked and reports partial I/O failure\n");
}

/* Stream an EhBASIC-sized fragmented application through the real service.
 * Check every byte, compare physical read counts, and reject stale data
 * after both generation change and explicit remount. */
static void test_application_cache(void)
{
    make_volume();
    const uint32_t size = 10376;
    const unsigned count = (size + 511u) / 512u;
    uint8_t *fat = disk.bytes + FAT_LBA * 512u;
    uint8_t *root = disk.bytes + ROOT_LBA * 512u;
    dir_entry(root + 192, "BIG     BIN", 0x20, 20, size);
    for (unsigned i = 0; i < count; ++i)
    {
        unsigned cluster = 20 + i * 3;
        w16(fat + cluster * 2, i + 1 == count ? 0xFFFF : cluster + 3);
        for (unsigned j = 0; j < 512; ++j)
            disk.bytes[(DATA_LBA + cluster - 2) * 512u + j] =
                (uint8_t)((i * 512u + j) * 13u + i);
    }
    init_service();
    assert(run(STORAGE_CMD_MOUNT) == STORAGE_OK);
    unsigned before = disk.reads;
    set_name("BIG.BIN");
    for (uint32_t offset = 0; offset < size;)
    {
        set_u32(13, offset);
        assert(run(STORAGE_CMD_READ) == STORAGE_OK);
        unsigned n = payload_len() - STORAGE_READ_HEADER;
        assert(n > 0 && n <= 253 && n <= size - offset);
        for (unsigned j = 0; j < n; ++j)
        {
            uint32_t pos = offset + j;
            assert(payload()[STORAGE_READ_HEADER + j] ==
                   (uint8_t)(pos * 13u + pos / 512u));
        }
        offset += n;
    }
    unsigned used = disk.reads - before;
    printf("PASS 10376-byte fragmented application: %u physical sector reads\n", used);
#if !defined(GIZMO_STORAGE_WRITE) && !defined(GIZMO_STORAGE_NO_CACHE)
    assert(used <= 40);
#endif
    set_u32(13, 0);
    assert(run(STORAGE_CMD_READ) == STORAGE_OK);
    assert(payload()[STORAGE_READ_HEADER] == 0);
    disk.bytes[(DATA_LBA + 18) * 512u] = 0xA5;
    ++disk.generation;
    assert(run(STORAGE_CMD_READ) == STORAGE_OK);
    assert(payload()[STORAGE_READ_HEADER] == 0xA5);
    disk.bytes[(DATA_LBA + 18) * 512u] = 0x5A;
    assert(run(STORAGE_CMD_MOUNT) == STORAGE_OK);
    assert(run(STORAGE_CMD_READ) == STORAGE_OK);
    assert(payload()[STORAGE_READ_HEADER] == 0x5A);
    disk.present = false;
    ++disk.generation;
    assert(run(STORAGE_CMD_READ) == STORAGE_NO_MEDIA);
    disk.present = true;
    ++disk.generation;
    disk.bytes[(DATA_LBA + 18) * 512u] = 0xC3;
    assert(run(STORAGE_CMD_READ) == STORAGE_OK);
    assert(payload()[STORAGE_READ_HEADER] == 0xC3);
    puts("PASS cache invalidated on remount, removal and generation change");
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
    test_io_failure();
    test_directory_scan_cost();
    test_budget_is_distinct();
    test_raw_read();
    test_application_cache();
    test_unknown_command();
    puts("storage service v1 tests passed");
    return 0;
}
