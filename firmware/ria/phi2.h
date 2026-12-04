/* GizmoOS RIA PHI2 clock.
 *
 * phi2.c holds the pure divider math, host-tested unchanged. phi2_hw.c holds
 * the Pico PIO bring-up and runs only after the board configuration is
 * verified. The 65C02-to-RP2350 ratio is 1:32: PHI2 = sys_clk / 32 / divider.
 */
#ifndef GIZMO_RIA_PHI2_H
#define GIZMO_RIA_PHI2_H

#include <stdbool.h>
#include <stdint.h>

#define PHI2_CLOCK_RATIO 32
#define PHI2_DEFAULT_KHZ 8000
#define PHI2_MIN_KHZ 250
#define PHI2_MAX_KHZ 8000

/* Quantize a requested PHI2 rate to the nearest rate the divider can make.
 * Returns the achievable rate in kHz and writes the PIO divider parts. */
uint16_t phi2_quantize(uint16_t freq_khz, uint32_t sys_khz,
                       uint16_t *div_int, uint8_t *div_frac);

/* Validate a requested rate and clamp it into the supported range. */
bool phi2_check_khz(uint16_t *freq_khz);

#endif /* GIZMO_RIA_PHI2_H */
