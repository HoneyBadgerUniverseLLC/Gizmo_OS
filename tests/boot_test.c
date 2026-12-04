/* Host test for the RIA boot orchestrator. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../firmware/common/boot.h"
#include "../firmware/common/ria_core.h"

static uint8_t xram[RIA_XRAM_SIZE];
static uint8_t sram[0x10000];

static bool verified;
static bool corrupt_bus;

/* Fake kernel image source: a fixed pattern repeated. */
typedef struct {
    size_t remaining;
} source_t;

static size_t image_read(void *ctx, uint8_t *buf, size_t capacity)
{
    source_t *src = ctx;
    size_t n = capacity < src->remaining ? capacity : src->remaining;
    for (size_t i = 0; i < n; i++)
        buf[i] = (uint8_t)(0x40 + i);
    src->remaining -= n;
    return n;
}

static bool board_verified(void *ctx)
{
    (void)ctx;
    return verified;
}

static void bus_write(void *ctx, uint16_t addr, uint8_t byte)
{
    (void)ctx;
    sram[addr] = byte;
}

static uint8_t bus_read(void *ctx, uint16_t addr)
{
    (void)ctx;
    uint8_t value = sram[addr];
    if (corrupt_bus && (addr & 1))
        value ^= 0xFF;
    return value;
}

static boot_cb_t make_cb(source_t *src)
{
    boot_cb_t cb;
    cb.board_verified = board_verified;
    cb.image_read = image_read;
    cb.bus_write = bus_write;
    cb.bus_read = bus_read;
    cb.ctx = src;
    return cb;
}

static void drive_boot(boot_state_t *boot, ria_core_t *core)
{
    for (int i = 0; i < 100 && !boot_task(boot, core); i++)
        ;
}

static void test_happy_path(void)
{
    ria_core_t core;
    boot_state_t boot;
    source_t src = {256};
    ria_core_init(&core, xram);

    verified = true;
    corrupt_bus = false;
    memset(sram, 0, sizeof sram);

    boot_cb_t cb = make_cb(&src);
    boot_init(&boot, &cb);
    boot.reset_vector = 0x0200;

    drive_boot(&boot, &core);
    assert(boot.phase == BOOT_RUNNING);
    assert(boot.result == BOOT_OK);
    assert(boot.bytes_loaded == 256);
    assert(!core.reset_held);

    /* The image pattern landed at 0x0200. */
    for (size_t i = 0; i < 256; i++)
        assert(sram[0x0200 + i] == (uint8_t)(0x40 + (i % 256)));
    assert(core.regs[0x1C] == 0x00 && core.regs[0x1D] == 0x02);

    printf("PASS test_happy_path\n");
}

static void test_waits_for_verification(void)
{
    ria_core_t core;
    boot_state_t boot;
    source_t src = {16};
    ria_core_init(&core, xram);

    verified = false;
    corrupt_bus = false;

    boot_cb_t cb = make_cb(&src);
    boot_init(&boot, &cb);

    assert(!boot_task(&boot, &core));
    assert(boot.phase == BOOT_WAIT_BOARD);
    assert(core.bus_high_z);
    assert(core.reset_held);

    /* Verify later, then the boot proceeds. */
    verified = true;
    drive_boot(&boot, &core);
    assert(boot.phase == BOOT_RUNNING);

    printf("PASS test_waits_for_verification\n");
}

static void test_verify_failure_stops_boot(void)
{
    ria_core_t core;
    boot_state_t boot;
    source_t src = {32};
    ria_core_init(&core, xram);

    verified = true;
    corrupt_bus = true;
    memset(sram, 0, sizeof sram);

    boot_cb_t cb = make_cb(&src);
    boot_init(&boot, &cb);
    boot.reset_vector = 0x0200;

    drive_boot(&boot, &core);
    assert(boot.phase == BOOT_FAILED);
    assert(boot.result == BOOT_ERR_VERIFY_FAILED);
    assert(core.reset_held); /* the CPU must never start on bad memory */

    printf("PASS test_verify_failure_stops_boot\n");
}

int main(void)
{
    test_happy_path();
    test_waits_for_verification();
    test_verify_failure_stops_boot();
    puts("Boot orchestrator tests passed");
    return 0;
}
