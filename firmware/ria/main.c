/* GizmoOS RIA firmware: independent 65C02 boot and console.
 *
 * Boot sequence (validated in tests/busmodel/action_boot_test.py):
 *   1. Every bus line high impedance, RESB held low.
 *   2. Start PHI2 at a slow, safe rate and the read-serve/write-capture/
 *      direction PIO machines.
 *   3. Program the self-modifying copy loop into the register window at
 *      $FFF0 and point reset at it.
 *   4. Release RESB; serve reads, patching the loop operands as the 65C02
 *      runs it and copies the kernel image into SRAM.
 *   5. Re-assert RESB, swap the reset vector to the kernel entry, release.
 *   6. Serve the register window and bridge the console over USB.
 *
 * This is compile-verified; the PIO phase timing is validated on hardware,
 * not in the host model.
 */
#include "ria_core.h"
#include "ria_console.h"
#include "memload.h"
#include "action.h"
#include "phi2.h"
#include "bus.h"
#include "bus_decode.h"

#include <pico/stdlib.h>
#include <stdio.h>
#include <stdint.h>

extern const unsigned char gizmo_kernel_image[];
extern const size_t gizmo_kernel_image_len;

#define SRAM_IMAGE_BASE 0x0200
#define SRAM_IMAGE_LEN 0xFD00 /* $0200..$FEFF inclusive */

static ria_core_t core;
static uint8_t xram[0x10000];
static action_load_t load;
static bool loading;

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
    uint8_t value = ria_core_reg_serve(&core, reg);
    ria_core_reg_effect(&core, reg);

    /* While the bootstrap loop runs, a read of the store-address high byte
     * ($FFF4) means the loop completed a store: patch the next operands. */
    if (loading && reg == 0x14)
    {
        if (!action_load_patch(&load, loop, loop_byte_off, loop_addr_off))
            loading = false;
    }
    return value;
}

static void handle_writes(void)
{
    uint32_t pins;
    while (ria_bus_poll_write(&pins))
    {
        ria_bus_sample_t sample = ria_bus_decode(pins);
        if (ria_bus_is_write(&sample))
            ria_core_reg_write(&core, sample.reg, sample.data);
    }
}

static void program_loop(void)
{
    memload_encode(loop, &loop_byte_off, &loop_addr_off);
    for (uint8_t i = 0; i < MEMLOAD_LEN; i++)
        core.regs[0x10 + i] = loop[i];
    core.action_active = true;
    ria_core_set_reset_vector(&core, MEMLOAD_BASE);
}

int main(void)
{
    stdio_init_all();
    ria_core_init(&core, xram);
    ria_console_t console;
    ria_console_init(&console, console_tx, console_rx, NULL);

    /* 1. Safe start: RESB low, everything else high impedance. */
    ria_bus_safe_start();
    ria_bus_dir_init();
    ria_bus_read_serve_init();
    ria_bus_write_capture_init();

    /* 2. Slow, safe PHI2 (250 kHz: divider 32 from 256 MHz). */
    ria_bus_start_phi2(256000);
    core.phi2_khz = 250;

    /* 3. Bootstrap loop at $FFF0, reset vector points at it. */
    action_load_init(&load, gizmo_kernel_image, SRAM_IMAGE_LEN, SRAM_IMAGE_BASE);
    program_loop();
    loading = true;

    /* 4. Release RESB and drive the loop to completion. */
    ria_bus_release_reset();
    while (loading)
    {
        ria_bus_read_poll(serve_reg, NULL);
        handle_writes();
    }

    /* 5. Re-assert RESB, swap to the kernel entry, release. */
    ria_bus_assert_reset();
    core.action_active = false;
    ria_core_set_reset_vector(&core, SRAM_IMAGE_BASE);
    ria_bus_release_reset();

    /* 6. Serve the window and bridge the console. */
    for (;;)
    {
        ria_bus_read_poll(serve_reg, NULL);
        handle_writes();
        ria_console_task(&core, &console);
    }

    return 0;
}
