/* Host test for the RIA firmware core.
 *
 * Compiles firmware/common/ria_core.c unchanged and drives it the way the
 * PIO/DMA bus layer and the host model will. Asserts the safe-startup
 * ordering (high impedance -> bus ready -> load -> vector -> release reset),
 * the register-window semantics and the FIFO bounds.
 */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../firmware/common/ria_core.h"

static uint8_t xram[RIA_XRAM_SIZE];
static uint8_t sram[0x10000];

static void bus_write(void *ctx, uint16_t addr, uint8_t byte)
{
    (void)ctx;
    sram[addr] = byte;
}

static uint8_t bus_read(void *ctx, uint16_t addr)
{
    (void)ctx;
    return sram[addr];
}

static uint8_t corrupt_read(void *ctx, uint16_t addr)
{
    (void)ctx;
    uint8_t value = sram[addr];
    return (addr & 0x03) == 0x02 ? value ^ 0xFF : value;
}

static void test_initial_safe_state(void)
{
    ria_core_t core;
    ria_core_init(&core, xram);

    assert(core.reset_held);
    assert(core.bus_high_z);
    assert(!core.memory_loaded);
    assert(!core.vector_set);

    /* Release is refused until the machine is safe. */
    assert(!ria_core_release_reset(&core));

    /* Vector can be set only while reset is held. */
    assert(ria_core_set_reset_vector(&core, 0x0200));
    assert(core.regs[0x1C] == 0x00);
    assert(core.regs[0x1D] == 0x02);

    printf("PASS test_initial_safe_state\n");
}

static void test_register_window(void)
{
    ria_core_t core;
    ria_core_init(&core, xram);

    /* TX/RX/READY. */
    assert(ria_core_reg_read(&core, 0x00) == RIA_TX_READY);
    assert(ria_core_rx_push(&core, 'A'));
    assert(ria_core_reg_read(&core, 0x00) == (RIA_TX_READY | RIA_RX_READY));
    assert(ria_core_reg_read(&core, 0x02) == 'A');
    assert(ria_core_reg_read(&core, 0x00) == RIA_TX_READY);

    /* CPU TX: bytes accumulate in the FIFO in order. */
    ria_core_reg_write(&core, 0x01, 'G');
    ria_core_reg_write(&core, 0x01, 'Z');
    assert(core.tx_fifo[0] == 'G' && core.tx_fifo[1] == 'Z');

    /* RW0 window with signed step. */
    ria_core_reg_write(&core, 0x06, 0x00);
    ria_core_reg_write(&core, 0x07, 0x80); /* 0x8000 */
    ria_core_reg_write(&core, 0x05, 0x01);
    ria_core_reg_write(&core, 0x04, 0xAA);
    ria_core_reg_write(&core, 0x04, 0xBB);
    assert(xram[0x8000] == 0xAA && xram[0x8001] == 0xBB);

    ria_core_reg_write(&core, 0x06, 0x00);
    ria_core_reg_write(&core, 0x07, 0x80);
    assert(ria_core_reg_read(&core, 0x04) == 0xAA);
    assert(ria_core_reg_read(&core, 0x04) == 0xBB);

    /* XSTACK LIFO and empty-stack bounds. */
    assert(ria_core_reg_read(&core, 0x0C) == 0);
    assert(core.xstack_ptr == RIA_XSTACK_SIZE);
    ria_core_reg_write(&core, 0x0C, 0x11);
    ria_core_reg_write(&core, 0x0C, 0x22);
    assert(ria_core_reg_read(&core, 0x0C) == 0x22);
    assert(ria_core_reg_read(&core, 0x0C) == 0x11);
    assert(ria_core_reg_read(&core, 0x0C) == 0);
    assert(core.xstack_ptr == RIA_XSTACK_SIZE);

    /* IRQ: read acknowledges. */
    core.irq_pending = RIA_IRQ_SIGINT;
    assert(ria_core_reg_read(&core, 0x10) == RIA_IRQ_SIGINT);
    assert(ria_core_reg_read(&core, 0x10) == 0);

    printf("PASS test_register_window\n");
}

static void test_fifo_bounds(void)
{
    ria_core_t core;
    ria_core_init(&core, xram);

    for (int i = 0; i < RIA_TX_FIFO; i++)
        assert(ria_core_tx_push(&core, (uint8_t)i));
    assert(!ria_core_tx_push(&core, 0xFF)); /* full */

    for (int i = 0; i < RIA_RX_FIFO; i++)
        assert(ria_core_rx_push(&core, (uint8_t)i));
    assert(!ria_core_rx_push(&core, 0xFF)); /* full */

    printf("PASS test_fifo_bounds\n");
}

static void test_memory_load_and_release(void)
{
    ria_core_t core;
    ria_core_init(&core, xram);

    uint8_t image[8] = {0x78, 0xD8, 0xA2, 0xFF, 0x9A, 0x4C, 0x00, 0x02};

    /* Load refuses before the bus is ready. */
    assert(!ria_core_load_memory(&core, image, sizeof image, 0x0200,
                                 bus_write, bus_read, NULL));
    ria_core_bus_ready(&core);

    /* Release refuses until memory is loaded and the vector is set. */
    assert(!ria_core_release_reset(&core));

    assert(ria_core_load_memory(&core, image, sizeof image, 0x0200,
                                bus_write, bus_read, NULL));
    for (size_t i = 0; i < sizeof image; i++)
        assert(sram[0x0200 + i] == image[i]);

    /* Release still refuses until the reset vector is set. */
    assert(!ria_core_release_reset(&core));
    assert(ria_core_set_reset_vector(&core, 0x0200));

    assert(ria_core_release_reset(&core));
    assert(!core.reset_held);

    /* Vector can no longer change once the CPU is running. */
    assert(!ria_core_set_reset_vector(&core, 0x0400));

    printf("PASS test_memory_load_and_release\n");
}

static void test_verify_rejects_mismatch(void)
{
    ria_core_t core;
    ria_core_init(&core, xram);
    ria_core_bus_ready(&core);

    uint8_t image[4] = {0x01, 0x02, 0x03, 0x04};
    /* A bus that corrupts byte 2 on read must fail the verify pass. */
    assert(!ria_core_load_memory(&core, image, sizeof image, 0x0300,
                                 bus_write, corrupt_read, NULL));
    assert(!core.memory_loaded);

    printf("PASS test_verify_rejects_mismatch\n");
}

static void test_serve_effect_split(void)
{
    ria_core_t core;
    ria_core_init(&core, xram);

    /* RX: serve returns the byte without popping; effect pops. */
    assert(ria_core_rx_push(&core, 'A'));
    assert(ria_core_rx_push(&core, 'B'));
    assert(ria_core_reg_serve(&core, 0x02) == 'A');
    assert(core.rx_count == 2); /* not popped yet */
    ria_core_reg_effect(&core, 0x02);
    assert(core.rx_count == 1);
    assert(ria_core_reg_serve(&core, 0x02) == 'B');

    /* READY: serve publishes the live flags. */
    assert(ria_core_reg_serve(&core, 0x00) == (RIA_TX_READY | RIA_RX_READY));
    ria_core_reg_effect(&core, 0x02); /* drain */
    assert(ria_core_reg_serve(&core, 0x00) == RIA_TX_READY);

    /* Action mode serves raw register bytes untouched by publishing. */
    core.action_active = true;
    core.regs[0x10] = 0xA9;
    core.irq_pending = RIA_IRQ_SIGINT;
    assert(ria_core_reg_serve(&core, 0x10) == 0xA9);
    ria_core_reg_effect(&core, 0x10);
    assert(core.irq_pending == RIA_IRQ_SIGINT); /* no ack while active */

    printf("PASS test_serve_effect_split\n");
}

static void test_storage_mailbox(void)
{
    ria_core_t core;
    ria_core_init(&core, xram);

    /* Idle: not busy, result zero. */
    assert(ria_core_reg_read(&core, RIA_SVC_CTL) == 0);

    /* A command write queues the command and reports busy immediately, so
     * the CPU can never observe a stale completion from the previous one. */
    ria_core_reg_write(&core, RIA_SVC_CTL, 0x04);
    assert(core.svc_pending && core.svc_command == 0x04);
    assert(ria_core_reg_read(&core, RIA_SVC_CTL) == RIA_SVC_BUSY);

    /* A second write while busy is ignored. */
    ria_core_reg_write(&core, RIA_SVC_CTL, 0x02);
    assert(core.svc_command == 0x04);

    /* The host loop completes the command and publishes the result. */
    core.svc_status = 3;
    core.svc_pending = false;
    assert(ria_core_reg_read(&core, RIA_SVC_CTL) == 3);

    /* The busy/result split also survives the serve/effect path the PIO
     * layer uses. */
    ria_core_reg_write(&core, RIA_SVC_CTL, 0x01);
    assert(ria_core_reg_serve(&core, RIA_SVC_CTL) == RIA_SVC_BUSY);
    ria_core_reg_effect(&core, RIA_SVC_CTL);
    assert(core.svc_pending);

    printf("PASS test_storage_mailbox\n");
}

int main(void)
{
    test_initial_safe_state();
    test_register_window();
    test_fifo_bounds();
    test_memory_load_and_release();
    test_verify_rejects_mismatch();
    test_serve_effect_split();
    test_storage_mailbox();
    puts("RIA core tests passed");
    return 0;
}
