/* GizmoOS RIA firmware: independent 65C02 boot and console.
 *
 * Boot sequence (model: tests/busmodel/verified_boot_test.py):
 * hold reset, pace PHI2 through the copy loop, read SRAM back via the
 * CPU and boot mailbox, then install vectors and release the kernel.
 * Physical GPIO timing and electrical behavior remain unqualified.
 */
#include "ria_core.h"
#include "ria_console.h"
#include "memload.h"
#include "action.h"
#include "bus.h"

#include <pico/stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <pico/stdio.h>

extern const unsigned char gizmo_kernel_image[];
extern const size_t gizmo_kernel_image_len;

#define SRAM_IMAGE_BASE 0x0200
#define SRAM_IMAGE_LEN 0xFD00 /* $0200..$FEFF inclusive */
#define KERNEL_IMAGE_LEN (0x10000u - SRAM_IMAGE_BASE)
#define VECTOR_OFFSET (0xFFFAu - SRAM_IMAGE_BASE)
#define BOOT_TIMEOUT_US 60000000u

static ria_core_t core;
static uint8_t xram[0x10000];
static action_load_t load;
static bool loading;
static bool verifying;
static bool boot_fault;
static action_verify_t verification;
static uint8_t verify_loop[ACTION_VERIFY_LEN];
static volatile uint32_t read_count;
static volatile uint32_t write_count;

static uint8_t loop[MEMLOAD_LEN];
static uint8_t loop_byte_off;
static uint8_t loop_addr_off;

/* Console USB CDC callbacks. */
static void console_tx(void *ctx, uint8_t byte)
{
    (void)ctx;
    putchar_raw((int)byte);
}

static bool console_rx(void *ctx, uint8_t *byte)
{
    (void)ctx;
    int c = getchar_timeout_us(0);
    if (c == PICO_ERROR_TIMEOUT)
        return false;
    *byte = (uint8_t)c;
    return true;
}

/* Serve one register read from the 65C02. */
static uint8_t serve_reg(void *ctx, uint8_t reg)
{
    (void)ctx;
    read_count++;
    uint8_t value = ria_core_reg_serve(&core, reg);
    ria_core_reg_effect(&core, reg);

    /* The final operand fetch precedes the final STA. Wait until the
     * following branch opcode fetch before handing off to the kernel. */
    if (loading)
    {
        action_event_t event = action_load_read(&load, reg, loop,
                                               loop_byte_off, loop_addr_off);
        if (event == ACTION_COMPLETE)
            loading = false;
        else if (event == ACTION_PATCHED)
            for (uint8_t i = 0; i < MEMLOAD_LEN; i++)
                core.regs[0x10 + i] = loop[i];
    }
    return value;
}

static void handle_write(void *ctx, uint8_t reg, uint8_t data)
{
    (void)ctx;
    write_count++;
    if (verifying)
    {
        if (reg != ACTION_VERIFY_MAILBOX)
        {
            boot_fault = true;
            return;
        }
        action_verify_result_t result = action_verify_byte(&verification, data, verify_loop);
        if (result == VERIFY_MISMATCH)
            boot_fault = true;
        else if (result == VERIFY_COMPLETE)
            verifying = false;
        else
        {
            core.regs[0x11] = verify_loop[1];
            core.regs[0x12] = verify_loop[2];
        }
    }
    else if (loading || core.action_active)
        boot_fault = true; /* Loader must not write its own register window. */
    else
        ria_core_reg_write(&core, reg, data);
}

static void bus_step(void)
{
    ria_bus_paced_step(serve_reg, handle_write, NULL);
}

static void hold_reset(void)
{
    ria_bus_assert_reset();
    core.reset_held = true;
}

static void reset_cycles(void)
{
    for (unsigned i = 0; i < 16; ++i)
        bus_step();
}

static void boot_failed(const char *reason)
{
    hold_reset();
    printf("BOOT FAILED: %s; loaded=%u verified=%u reads=%u writes=%u\r\n",
           reason, (unsigned)load.pos, (unsigned)verification.pos,
           (unsigned)read_count, (unsigned)write_count);
    for (;;) sleep_ms(100);
}

static void run_boot_phase(bool *active)
{
    uint32_t start = time_us_32();
    while (*active && !boot_fault)
    {
        bus_step();
        if (time_us_32() - start > BOOT_TIMEOUT_US)
            boot_failed("transfer timed out");
    }
    if (boot_fault)
        boot_failed("unexpected boot write or SRAM readback mismatch");
}

static void program_loop(void)
{
    memload_encode(loop, &loop_byte_off, &loop_addr_off);
    if (!action_load_patch(&load, loop, loop_byte_off, loop_addr_off))
        for (;;) sleep_ms(100);
    for (uint8_t i = 0; i < MEMLOAD_LEN; i++)
        core.regs[0x10 + i] = loop[i];
    core.action_active = true;
    ria_core_set_reset_vector(&core, MEMLOAD_BASE);
}

int main(void)
{
    ria_bus_safe_start(); /* Hold reset before USB setup. */
    stdio_init_all();
    sleep_ms(2000); /* let the USB CDC enumerate before the first output */
    printf("GizmoOS RIA boot\r\n");
    if (gizmo_kernel_image_len != KERNEL_IMAGE_LEN ||
        gizmo_kernel_image[VECTOR_OFFSET + 2] != (SRAM_IMAGE_BASE & 0xFF) ||
        gizmo_kernel_image[VECTOR_OFFSET + 3] != (SRAM_IMAGE_BASE >> 8))
    {
        printf("BOOT FAILED: invalid embedded kernel image or reset vector\r\n");
        for (;;) sleep_ms(100); /* Do not release RESB on an invalid image. */
    }
    ria_core_init(&core, xram);
    ria_console_t console;
    ria_console_init(&console, console_tx, console_rx, NULL);

    /* Diagnostic bus mode: each PHI2 cycle waits for software service.
     * This avoids a free-running clock outrunning USB or register handling.
     * Hardware timing and bus ownership still require physical qualification. */
    ria_bus_paced_init();
    ria_core_bus_ready(&core);
    core.phi2_khz = 0; /* Variable diagnostic clock, not a fixed frequency. */

    action_load_init(&load, gizmo_kernel_image, SRAM_IMAGE_LEN, SRAM_IMAGE_BASE);
    program_loop();
    printf("loading kernel image...\r\n");
    reset_cycles();
    loading = true;
    core.reset_held = false;
    ria_bus_release_reset();
    run_boot_phase(&loading);

    /* Read every SRAM byte back via the physical CPU before kernel entry. */
    hold_reset();
    action_verify_init(&verification, gizmo_kernel_image, SRAM_IMAGE_LEN,
                       SRAM_IMAGE_BASE, verify_loop);
    for (uint8_t i = 0; i < ACTION_VERIFY_LEN; ++i)
        core.regs[0x10 + i] = verify_loop[i];
    ria_core_set_reset_vector(&core, MEMLOAD_BASE);
    printf("verifying kernel SRAM...\r\n");
    reset_cycles();
    verifying = true;
    core.reset_held = false;
    ria_bus_release_reset();
    run_boot_phase(&verifying);

    hold_reset();
    for (uint8_t i = 0; i < 6; ++i)
        core.regs[0x1A + i] = gizmo_kernel_image[VECTOR_OFFSET + i];
    core.action_active = false;
    ria_core_memory_loaded(&core);
    if (!ria_core_set_reset_vector(&core, SRAM_IMAGE_BASE))
        boot_failed("invalid kernel reset vector");
    reset_cycles();
    if (boot_fault)
        boot_failed("unexpected write during reset");
    if (!ria_core_release_reset(&core))
        boot_failed("kernel release refused");
    printf("kernel SRAM verified, booting 65C02\r\n");
    ria_bus_release_reset();

    for (;;)
    {
        bus_step();
        ria_console_task(&core, &console);
    }

    return 0;
}
