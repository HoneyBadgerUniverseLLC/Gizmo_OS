/* GizmoOS RIA console task: the hardware-independent half of console I/O.
 *
 * Bridges the ria_core_t console FIFOs and the host byte sinks/sources
 * (USB CDC on the board, fake callbacks in the host test). It runs as one
 * step of the main loop; the PIO/DMA bus layer calls the same core that
 * this task drains and fills, so bytes the 65C02 writes to $FFE1 reach the
 * host and host bytes land in $FFE2.
 */
#ifndef GIZMO_RIA_CONSOLE_H
#define GIZMO_RIA_CONSOLE_H

#include "ria_core.h"

#include <stdbool.h>
#include <stdint.h>

/* TX sink: deliver one console byte to the host. */
typedef void (*ria_console_tx)(void *ctx, uint8_t byte);
/* RX source: true when a byte was available and returned. */
typedef bool (*ria_console_rx)(void *ctx, uint8_t *byte);

typedef struct {
    ria_console_tx tx;
    ria_console_rx rx;
    void *ctx;
} ria_console_t;

void ria_console_init(ria_console_t *console, ria_console_tx tx,
                      ria_console_rx rx, void *ctx);

/* Drain the TX FIFO to the sink, then fill the RX FIFO from the source up
 * to its bound. Returns true when any byte moved. */
bool ria_console_task(ria_core_t *core, ria_console_t *console);

#endif /* GIZMO_RIA_CONSOLE_H */
