/* GizmoOS RIA bus: safe startup, reset and clock management.
 *
 * Every bus line starts high impedance and RESB is held low. The PHI2 clock
 * is started only after the board configuration is verified, and RESB is
 * released only after memory is loaded and the reset vector is set. The
 * read/write PIO machines that serve the register window are the next
 * increment; this layer is the electrically safe base they build on.
 */
#ifndef GIZMO_RIA_BUS_H
#define GIZMO_RIA_BUS_H

#include <stdbool.h>
#include <stdint.h>

#define CPU_RESB_PIN 26
#define CPU_IRQB_PIN 22
#define CPU_PHI2_PIN 21
#define RIA_CS_PIN 6
#define RIA_RWB_PIN 7
#define RIA_DATA_PIN_BASE 8
#define RIA_ADDR_PIN_BASE 16

/* Enter the safe state: RESB low, every other bus line high impedance. */
void ria_bus_safe_start(void);

/* Start the free-running PHI2 clock at the requested rate. Called only after
 * the board configuration is verified. The poll-served read machine needs a
 * slow bring-up rate until a hardware-timed service replaces polling. */
void ria_bus_start_phi2(uint32_t sys_khz, uint16_t freq_khz);

/* RESB control. assert = hold the 65C02 in reset (safe default). */
void ria_bus_assert_reset(void);
void ria_bus_release_reset(void);
bool ria_bus_reset_held(void);

/* Start the write-capture machine and poll captured write words. */
void ria_bus_write_capture_init(void);
bool ria_bus_poll_write(uint32_t *pins);

/* Start the data-direction gate and the poll-served read machine. The read
 * machine hands each captured register address to the core, which answers
 * through ria_core_reg_read() and returns the byte. */
void ria_bus_dir_init(void);
void ria_bus_read_serve_init(void);
bool ria_bus_read_poll(uint8_t (*reg_read)(void *ctx, uint8_t reg), void *ctx);

/* Diagnostic paced clock: a complete bus cycle is serviced before the
 * next rising edge. The W65C02S is static; PHI2 can remain low between
 * cycles. Do not initialize the PIO bus machines in this mode. */
typedef uint8_t (*ria_bus_read_cb)(void *ctx, uint8_t reg);
typedef void (*ria_bus_write_cb)(void *ctx, uint8_t reg, uint8_t value);
void ria_bus_paced_init(void);
void ria_bus_paced_step(ria_bus_read_cb read_cb, ria_bus_write_cb write_cb,
                        void *ctx);

/* Bounded hardware-paced burst. Stops at the first selected register,
 * completes that cycle, and returns with PHI2 low and data high impedance. */
void ria_bus_pio_init(void);
void ria_bus_pio_burst(unsigned count, ria_bus_read_cb read_cb,
                       ria_bus_write_cb write_cb, void *ctx);

#endif /* GIZMO_RIA_BUS_H */
