/* Host test for the storage write commands (storage ABI v1.2 + write).
 *
 * Compiled with GIZMO_STORAGE_WRITE. Drives the service through the XRAM
 * request/response blocks over a real FAT16 volume, so the name validation,
 * the create/delete/rename path and the read-back through CAT are all
 * covered together. Fault injection checks that a failed write reports an
 * error and leaves previously written files intact.
 */
#include "../firmware/common/storage_service.h"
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

static uint8_t xram[0x10000];
static uint8_t disk[TOTAL * 512u];
static unsigned fail_write_at, writes;
static storage_service_t service;

static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) { put16(p, (uint16_t)v); put16(p + 2, (uint16_t)(v >> 16)); }

static void make_volume(void)
{
    memset(disk, 0, sizeof disk);
    disk[0] = 0xEB;
    put16(disk + 11, 512);
    disk[13] = 1;
    put16(disk + 14, RESERVED);
    disk[16] = FATS;
    put16(disk + 17, ROOT_ENTRIES);
    put16(disk + 19, TOTAL);
    put16(disk + 22, FAT_SECTORS);
    disk[510] = 0x55;
    disk[511] = 0xAA;
    for (unsigned copy = 0; copy < FATS; ++copy)
    {
        uint8_t *fat = disk + (RESERVED + copy * FAT_SECTORS) * 512u;
        put16(fat + 0, 0xFFF8);
        put16(fat + 2, 0xFFFF);
    }
}

static uint32_t media_sectors(void *ctx) { (void)ctx; return TOTAL; }
static uint32_t media_generation(void *ctx) { (void)ctx; return 1; }
static bool media_read(void *ctx, uint32_t gen, uint32_t lba, uint8_t *out)
{
    (void)ctx;
    if (gen != 1 || lba >= TOTAL) return false;
    memcpy(out, disk + lba * 512u, 512);
    return true;
}
static bool media_write(void *ctx, uint32_t gen, uint32_t lba,
                        const uint8_t *in)
{
    (void)ctx;
    if (gen != 1 || lba >= TOTAL) return false;
    if (++writes == fail_write_at) return false;
    memcpy(disk + lba * 512u, in, 512);
    return true;
}

static void init_service(void)
{
    storage_media_t media = {
        media_sectors, media_generation, media_read, media_write, NULL
    };
    memset(xram, 0, sizeof xram);
    storage_service_init(&service, xram, &media);
}

static uint8_t run(uint8_t command) { return storage_service_execute(&service, command); }
static const uint8_t *payload(void) { return xram + STORAGE_RESP_ADDR + 1; }
static unsigned payload_len(void) { return xram[STORAGE_RESP_ADDR]; }
static bool payload_is(const char *text)
{
    size_t n = strlen(text);
    return payload_len() == n && memcmp(payload(), text, n) == 0;
}

static void set_name(unsigned offset, const char *name)
{
    memset(xram + STORAGE_REQ_ADDR + offset, 0, STORAGE_NAME_MAX);
    memcpy(xram + STORAGE_REQ_ADDR + offset, name, strlen(name));
}

static uint8_t create(const char *name, const char *text)
{
    set_name(0, name);
    uint16_t len = (uint16_t)strlen(text);
    put16(xram + STORAGE_REQ_ADDR + 13, len);
    memcpy(xram + STORAGE_REQ_ADDR + 15, text, len);
    return run(STORAGE_CMD_WRITE);
}

/* Read a file back through CAT and compare. */
static void expect_content(const char *name, const char *text)
{
    set_name(0, name);
    uint32_t offset = 0;
    char got[256];
    size_t n = 0;
    for (;;)
    {
        put32(xram + STORAGE_REQ_ADDR + 13, offset);
        uint8_t status = run(STORAGE_CMD_CAT);
        assert(status == STORAGE_OK || status == STORAGE_END);
        const uint8_t *p = payload();
        unsigned len = payload_len();
        assert(len >= STORAGE_CAT_HEADER);
        uint16_t consumed = (uint16_t)(p[0] | (uint16_t)p[1] << 8);
        unsigned produced = p[2];
        assert(STORAGE_CAT_HEADER + produced == len);
        memcpy(got + n, p + STORAGE_CAT_HEADER, produced);
        n += produced;
        offset += consumed;
        if (status == STORAGE_END) break;
        assert(consumed);
    }
    assert(n == strlen(text));
    assert(memcmp(got, text, n) == 0);
}

static void test_create_and_read_back(void)
{
    make_volume();
    init_service();
    assert(create("HELLO.TXT", "hello") == STORAGE_OK);
    assert(payload_is("created HELLO.TXT, 5 bytes\r\n"));
    expect_content("HELLO.TXT", "hello");

    /* A fresh mount (new service) must see it too. */
    init_service();
    expect_content("HELLO.TXT", "hello");
    printf("PASS create is visible to CAT and survives a remount\n");
}

static void test_refusals(void)
{
    make_volume();
    init_service();
    assert(create("A.TXT", "one") == STORAGE_OK);
    assert(create("A.TXT", "two") == STORAGE_EXISTS);
    expect_content("A.TXT", "one");
    assert(create("BAD*NAME", "x") == STORAGE_BAD_REQUEST);
    assert(create("TOOLONGNAME.TXT", "x") == STORAGE_BAD_REQUEST);

    set_name(0, "MISSING.TXT");
    assert(run(STORAGE_CMD_DELETE) == STORAGE_NOT_FOUND);
    printf("PASS no overwrite, bad names and missing deletes are refused\n");
}

static void test_delete_and_rename(void)
{
    make_volume();
    init_service();
    assert(create("A.TXT", "alpha") == STORAGE_OK);
    set_name(0, "A.TXT");
    assert(run(STORAGE_CMD_DELETE) == STORAGE_OK);
    assert(payload_is("deleted A.TXT\r\n"));
    set_name(0, "A.TXT");
    assert(run(STORAGE_CMD_STAT) == STORAGE_NOT_FOUND);

    assert(create("B.TXT", "beta") == STORAGE_OK);
    set_name(0, "B.TXT");
    set_name(16, "C.TXT");
    assert(run(STORAGE_CMD_RENAME) == STORAGE_OK);
    assert(payload_is("renamed B.TXT to C.TXT\r\n"));
    expect_content("C.TXT", "beta");
    set_name(0, "B.TXT");
    assert(run(STORAGE_CMD_STAT) == STORAGE_NOT_FOUND);

    /* Rename onto an existing name is refused. */
    assert(create("D.TXT", "delta") == STORAGE_OK);
    set_name(0, "C.TXT");
    set_name(16, "D.TXT");
    assert(run(STORAGE_CMD_RENAME) == STORAGE_EXISTS);
    expect_content("C.TXT", "beta");
    printf("PASS delete and rename work through the ABI and refuse collisions\n");
}

static void test_fault_injection(void)
{
    unsigned failures = 0;
    for (unsigned fail = 1; fail < 40; ++fail)
    {
        make_volume();
        init_service();
        assert(create("KEEP.TXT", "keep") == STORAGE_OK);
        writes = 0;
        fail_write_at = fail;
        uint8_t status = create("NEW.TXT", "payload");
        fail_write_at = 0;
        if (status == STORAGE_OK)
            break; /* every write in the sequence has been failed once */
        assert(status == STORAGE_IO);
        ++failures;
        /* Remount: the earlier file must be untouched, and any NEW.TXT must
         * be complete rather than partial. */
        init_service();
        expect_content("KEEP.TXT", "keep");
        set_name(0, "NEW.TXT");
        if (run(STORAGE_CMD_STAT) == STORAGE_OK)
            expect_content("NEW.TXT", "payload");
    }
    assert(failures >= 4);
    printf("PASS %u write faults report I/O and never corrupt existing files\n",
           failures);
}

static void test_unwritable_media(void)
{
    storage_media_t media = {
        media_sectors, media_generation, media_read, NULL, NULL
    };
    memset(xram, 0, sizeof xram);
    storage_service_init(&service, xram, &media);
    set_name(0, "X.TXT");
    put16(xram + STORAGE_REQ_ADDR + 13, 1);
    xram[STORAGE_REQ_ADDR + 15] = 'x';
    assert(run(STORAGE_CMD_WRITE) == STORAGE_UNSUPPORTED);
    printf("PASS media without a write callback reports not supported\n");
}

static void test_dense_allocation(void)
{
    make_volume();
    for (unsigned copy = 0; copy < FATS; ++copy)
    {
        uint8_t *fat = disk + (RESERVED + copy * FAT_SECTORS) * 512u;
        for (unsigned c = 2; c < 3000; ++c)
            put16(fat + c * 2u, 0xFFFF);
    }
    init_service();
    assert(create("LATE.TXT", "payload") == STORAGE_OK);
    expect_content("LATE.TXT", "payload");
    init_service();
    service.read_limit = 3;
    assert(create("BUDGET.TXT", "x") == STORAGE_BUDGET);
    puts("PASS dense allocation stays within budget; exhaustion reported distinctly");
}

int main(void)
{
    test_dense_allocation();
    test_create_and_read_back();
    test_refusals();
    test_delete_and_rename();
    test_fault_injection();
    test_unwritable_media();
    puts("storage write tests passed");
    return 0;
}
