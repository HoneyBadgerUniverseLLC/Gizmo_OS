/* Host test for the RIA console task. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../firmware/common/ria_console.h"
#include "../firmware/common/ria_core.h"

static uint8_t xram[RIA_XRAM_SIZE];

/* TX sink collects bytes into a buffer. */
static uint8_t sink[64];
static size_t sink_len;

static void tx_sink(void *ctx, uint8_t byte)
{
    (void)ctx;
    sink[sink_len++] = byte;
}

/* RX source feeds a fixed string once, then reports empty. */
typedef struct {
    const uint8_t *data;
    size_t len;
    size_t pos;
} rx_feed_t;

static bool rx_source(void *ctx, uint8_t *byte)
{
    rx_feed_t *feed = ctx;
    if (feed->pos >= feed->len)
        return false;
    *byte = feed->data[feed->pos++];
    return true;
}

static void test_tx_drain(void)
{
    ria_core_t core;
    ria_console_t console;
    ria_core_init(&core, xram);
    memset(sink, 0, sizeof sink);
    sink_len = 0;
    ria_console_init(&console, tx_sink, NULL, NULL);

    assert(ria_core_tx_push(&core, 'A'));
    assert(ria_core_tx_push(&core, 'B'));
    assert(ria_core_tx_push(&core, 'C'));

    assert(ria_console_task(&core, &console));
    assert(sink_len == 3);
    assert(sink[0] == 'A' && sink[1] == 'B' && sink[2] == 'C');
    assert(core.tx_count == 0);

    /* Nothing left to move. */
    assert(!ria_console_task(&core, &console));

    printf("PASS test_tx_drain\n");
}

static void test_rx_fill(void)
{
    ria_core_t core;
    ria_console_t console;
    ria_core_init(&core, xram);
    rx_feed_t feed = {(const uint8_t *)"hello", 5, 0};
    ria_console_init(&console, NULL, rx_source, &feed);

    assert(ria_console_task(&core, &console));
    assert(core.rx_count == 5);
    for (int i = 0; i < 5; i++)
        assert(ria_core_reg_read(&core, 0x02) == "hello"[i]);
    assert(core.rx_count == 0);

    printf("PASS test_rx_fill\n");
}

static void test_rx_respects_bound(void)
{
    ria_core_t core;
    ria_console_t console;
    ria_core_init(&core, xram);

    static uint8_t big[64];
    memset(big, 'x', sizeof big);
    rx_feed_t feed = {big, sizeof big, 0};
    ria_console_init(&console, NULL, rx_source, &feed);

    ria_console_task(&core, &console);
    assert(core.rx_count == RIA_RX_FIFO); /* capped, not overflowed */
    assert(feed.pos == RIA_RX_FIFO);       /* stopped reading at the bound */

    printf("PASS test_rx_respects_bound\n");
}

int main(void)
{
    test_tx_drain();
    test_rx_fill();
    test_rx_respects_bound();
    puts("RIA console task tests passed");
    return 0;
}
