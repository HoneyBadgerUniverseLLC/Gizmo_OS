/* GizmoOS RIA core: the hardware-independent half of the RIA firmware.
 *
 * This module owns the register window the 65C02 sees at $FFE0-$FFFF, the
 * bounded console FIFOs, the XRAM windows (RW0/RW1), the XSTACK, the IRQ
 * latch, and the reset/clock/memory-load state machine. It has no Pico
 * dependencies so the same code runs in the host bus model test and on the
 * real board. The PIO/DMA bus servicing layer calls into it.
 */
#ifndef GIZMO_RIA_CORE_H
#define GIZMO_RIA_CORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define RIA_REG_COUNT 0x20
#define RIA_XRAM_SIZE 0x10000
#define RIA_XSTACK_SIZE 0x200
#define RIA_TX_FIFO 16
#define RIA_RX_FIFO 32

/* READY bits. */
#define RIA_TX_READY 0x80
#define RIA_RX_READY 0x40

/* IRQ flag bits. */
#define RIA_IRQ_VSYNC 0x80
#define RIA_IRQ_SIGINT 0x40

/* Storage service control register ($FFE3). The bus callback only records
 * the command and marks the service busy; the RIA main loop executes it. */
#define RIA_SVC_CTL 0x03
#define RIA_SVC_BUSY 0x80
#define RIA_SVC_RESULT 0x3F

typedef struct {
    uint8_t regs[RIA_REG_COUNT];
    uint8_t *xram;

    /* Bounded console FIFOs. */
    uint8_t tx_fifo[RIA_TX_FIFO];
    uint8_t tx_head;
    uint8_t tx_count;
    uint8_t rx_fifo[RIA_RX_FIFO];
    uint8_t rx_head;
    uint8_t rx_count;

    /* 512-byte XSTACK; xstack_ptr indexes the next byte a pop returns.
     * An empty stack returns zero without accessing beyond the array. */
    uint8_t xstack[RIA_XSTACK_SIZE];
    uint16_t xstack_ptr;

    /* Boot / bus state. */
    bool reset_held;      /* RESB is low; the 65C02 is stopped. */
    bool bus_high_z;      /* All bus lines high impedance. */
    bool memory_loaded;   /* Kernel image written and verified. */
    bool vector_set;      /* Reset vector programmed. */
    bool action_active;   /* Bootstrap loop owns the window: serve raw, no publish. */
    uint16_t reset_vector;
    uint16_t phi2_khz;

    /* IRQ state. */
    uint8_t irq_enabled;
    uint8_t irq_pending;

    /* Storage service mailbox. svc_pending is cleared by the host loop. */
    bool svc_pending;
    uint8_t svc_command;
    uint8_t svc_status;
} ria_core_t;

/* Console byte sinks/sources the host layer supplies (USB CDC on hardware). */
typedef void (*ria_core_tx_cb)(void *ctx, uint8_t byte);
typedef bool (*ria_core_rx_cb)(void *ctx, uint8_t *byte);

/* Initialize the core into the safe state: everything high impedance, reset
 * held, vectors unset. No bus line is driven until the caller verifies the
 * board configuration and calls ria_core_bus_ready(). */
void ria_core_init(ria_core_t *core, uint8_t *xram);

/* Mark the board configuration verified and the bus safe to drive. */
void ria_core_bus_ready(ria_core_t *core);

/* Register window access, the same path the PIO read/write machines use. */
uint8_t ria_core_reg_read(ria_core_t *core, uint8_t reg);
void ria_core_reg_write(ria_core_t *core, uint8_t reg, uint8_t value);

/* Hardware read-serve path. The PIO/DMA serves the raw register byte; the
 * host publishes the computed registers (READY, RX, RW, XSTACK, IRQ) only
 * when the bootstrap loop is not active, and applies read side effects
 * separately after serving. */
void ria_core_publish(ria_core_t *core, uint8_t reg);
uint8_t ria_core_reg_serve(ria_core_t *core, uint8_t reg);
void ria_core_reg_effect(ria_core_t *core, uint8_t reg);

/* Console FIFO maintenance. */
bool ria_core_tx_empty(const ria_core_t *core);
bool ria_core_tx_push(ria_core_t *core, uint8_t byte);
bool ria_core_rx_push(ria_core_t *core, uint8_t byte);

/* Program the reset vector. Only valid while reset is held. */
bool ria_core_set_reset_vector(ria_core_t *core, uint16_t vector);

/* Record that memory has been loaded and verified by the caller, so
 * ria_core_release_reset will permit startup. */
void ria_core_memory_loaded(ria_core_t *core);

/* Load memory while reset is held. Writes the image through the caller's
 * bus write callback and verifies through the read callback; returns false
 * on any mismatch. The bus must be ready and reset must be held. */
typedef void (*ria_core_bus_write)(void *ctx, uint16_t addr, uint8_t byte);
typedef uint8_t (*ria_core_bus_read)(void *ctx, uint16_t addr);
bool ria_core_load_memory(ria_core_t *core, const uint8_t *image, size_t len,
                          uint16_t base, ria_core_bus_write write_cb,
                          ria_core_bus_read read_cb, void *ctx);

/* Release RESB. Refuses until the bus is ready, memory is loaded and the
 * reset vector is set, so the CPU never starts on invalid state. */
bool ria_core_release_reset(ria_core_t *core);

/* IRQ latch. */
void ria_core_trigger_irq(ria_core_t *core, uint8_t flags);
bool ria_core_irq_asserted(const ria_core_t *core);

#endif /* GIZMO_RIA_CORE_H */
