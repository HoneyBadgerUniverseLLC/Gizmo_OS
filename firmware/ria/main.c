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
#include <hardware/structs/pio.h>
#include <hardware/pio.h>
#include <hardware/clocks.h>
#include <pico/stdio.h>

extern const unsigned char gizmo_kernel_image[];
extern const size_t gizmo_kernel_image_len;

#define SRAM_IMAGE_BASE 0x0200
#define SRAM_IMAGE_LEN 0xFD00 /* $0200..$FEFF inclusive */
#define KERNEL_IMAGE_LEN (0x10000u - SRAM_IMAGE_BASE)
#define VECTOR_OFFSET (0xFFFAu - SRAM_IMAGE_BASE)
#define BOOT_PHI2_KHZ 62u

static ria_core_t core;
static uint8_t xram[0x10000];
static action_load_t load;
static bool loading;
static volatile uint32_t read_count;
static volatile uint32_t write_count;
static volatile uint8_t last_regs[8];
static volatile uint32_t last_regs_pos;
static volatile uint8_t first_regs[16];
static volatile uint32_t first_regs_pos;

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
    last_regs[last_regs_pos % 8] = reg;
    last_regs_pos++;
    if (first_regs_pos < 16)
        first_regs[first_regs_pos++] = reg;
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

static void handle_writes(void)
{
    uint32_t pins;
    while (ria_bus_poll_write(&pins))
    {
        write_count++;
        ria_bus_sample_t sample = ria_bus_decode(pins);
        if (ria_bus_is_write(&sample))
            ria_core_reg_write(&core, sample.reg, sample.data);
    }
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

    /* 1. Safe start: RESB low, everything else high impedance. */
    ria_bus_dir_init();
    ria_bus_read_serve_init();
    ria_bus_write_capture_init();

    /* 2. Slow experimental PHI2; use the measured SDK clock configuration. */
    ria_bus_start_phi2(clock_get_hz(clk_sys) / 1000u, BOOT_PHI2_KHZ);
    core.phi2_khz = BOOT_PHI2_KHZ;

    /* 3. Bootstrap loop at $FFF0, reset vector points at it. */
    action_load_init(&load, gizmo_kernel_image, SRAM_IMAGE_LEN, SRAM_IMAGE_BASE);
    program_loop();
    loading = true;

    /* 4. Release RESB and drive the loop to completion. */
    printf("loading kernel image...\r\n");
    ria_bus_release_reset();
    uint32_t load_start = time_us_32();
    while (loading)
    {
        ria_bus_read_poll(serve_reg, NULL);
        handle_writes();
        if (time_us_32() - load_start > 30000000u)
        {
            ria_bus_assert_reset();
            printf("BOOT FAILED: loading timed out after %u us\r\n",
                   time_us_32() - load_start);
            printf("reads=%u writes=%u last=[%u,%u,%u,%u,%u,%u,%u,%u]\r\n",
                   read_count, write_count,
                   last_regs[0], last_regs[1], last_regs[2], last_regs[3],
                   last_regs[4], last_regs[5], last_regs[6], last_regs[7]);
            printf("first16=[%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u]\r\n",
                   first_regs[0], first_regs[1], first_regs[2], first_regs[3],
                   first_regs[4], first_regs[5], first_regs[6], first_regs[7],
                   first_regs[8], first_regs[9], first_regs[10], first_regs[11],
                   first_regs[12], first_regs[13], first_regs[14], first_regs[15]);
            printf("read SM pio0/sm3: fdebug=0x%08x tx_level=%d rx_level=%d pinctrl=%08x\r\n",
                   pio0_hw->fdebug,
                   pio_sm_get_tx_fifo_level(pio0, 3),
                   pio_sm_get_rx_fifo_level(pio0, 3),
                   pio0_hw->sm[3].pinctrl);
            for (;;) sleep_ms(100); /* Stay in reset; never boot partial SRAM. */
        }
    }

    /* 5. Re-assert RESB, swap to the kernel entry, release. */
    ria_bus_assert_reset();
    /* Copy all vectors, not only RESET: BRK needs the IRQ vector. Keep
     * RESB asserted for multiple PHI2 cycles while servicing the window. */
    for (uint8_t i = 0; i < 6; ++i)
        core.regs[0x1A + i] = gizmo_kernel_image[VECTOR_OFFSET + i];
    core.action_active = false;
    ria_core_set_reset_vector(&core, SRAM_IMAGE_BASE);
    uint32_t reset_start = time_us_32();
    while (time_us_32() - reset_start < 1000u)
    {
        ria_bus_read_poll(serve_reg, NULL);
        handle_writes();
    }
    printf("kernel transfer complete (readback unverified), booting 65C02\r\n");
    ria_bus_release_reset();

    /* 6. Serve the window and bridge the console. */
    for (;;)
    {
        ria_bus_read_poll(serve_reg, NULL);
        handle_writes();
        ria_console_task(&core, &console);
        tight_loop_contents();
    }

    return 0;
}
