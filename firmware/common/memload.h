/* GizmoOS RIA memory-load bootstrap loop encoder.
 *
 * The RIA loads 6502 memory while the CPU is held in reset by programming a
 * tiny self-modifying loop into its register window at $FFF0 and releasing
 * reset. The loop is:
 *
 *   $FFF0  A9 xx      LDA #byte
 *   $FFF2  8D lo hi   STA addr
 *   $FFF5  80 F9      BRA $FFF0
 *
 * The RIA patches the byte operand and the store address as the CPU runs the
 * loop, watching the bus to know when the CPU has taken each value. This
 * module only encodes the loop bytes and reports the operand offsets; the
 * patching and bus timing live in the hardware layer.
 */
#ifndef GIZMO_MEMLOAD_H
#define GIZMO_MEMLOAD_H

#include <stdint.h>

#define MEMLOAD_BASE 0xFFF0
#define MEMLOAD_LEN 7

/* Encode the loop. Returns the LDA operand offset and the STA address
 * operand offset (low byte) within the 7-byte loop. */
void memload_encode(uint8_t loop[MEMLOAD_LEN], uint8_t *byte_off, uint8_t *addr_off);

/* Patch the byte and address operands into an encoded loop. */
void memload_patch(uint8_t loop[MEMLOAD_LEN], uint8_t value, uint16_t addr,
                   uint8_t byte_off, uint8_t addr_off);

#endif /* GIZMO_MEMLOAD_H */
