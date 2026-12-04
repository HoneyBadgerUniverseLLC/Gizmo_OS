/* GizmoOS RIA console task implementation. See ria_console.h. */
#include "ria_console.h"

void ria_console_init(ria_console_t *console, ria_console_tx tx,
                      ria_console_rx rx, void *ctx)
{
    console->tx = tx;
    console->rx = rx;
    console->ctx = ctx;
}

bool ria_console_task(ria_core_t *core, ria_console_t *console)
{
    bool moved = false;

    while (core->tx_count)
    {
        uint8_t byte = core->tx_fifo[core->tx_head];
        core->tx_head = (core->tx_head + 1) % RIA_TX_FIFO;
        core->tx_count--;
        console->tx(console->ctx, byte);
        moved = true;
    }

    if (console->rx)
    {
        uint8_t byte;
        while (core->rx_count < RIA_RX_FIFO && console->rx(console->ctx, &byte))
        {
            if (!ria_core_rx_push(core, byte))
                break;
            moved = true;
        }
    }

    return moved;
}
