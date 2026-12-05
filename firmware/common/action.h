/* GizmoOS RIA memory-load action loop state machine.
 *
 * The firmware programs a self-modifying copy loop into the RIA register
 * window at $FFF0 and releases reset; the 65C02 runs the loop and copies the
 * kernel image into SRAM. Each time the CPU reads the store-address high byte
 * ($FFF4) the firmware patches the next byte and address operands. This
 * module is the hardware-independent half of that patching, host-tested
 * against the same protocol validated in tests/busmodel/action_boot_test.py.
 */
#ifndef GIZMO_ACTION_H
#define GIZMO_ACTION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    const uint8_t *image;
    size_t len;
    size_t pos;
    uint16_t base;
    bool final_store_pending;
} action_load_t;

void action_load_init(action_load_t *a, const uint8_t *image, size_t len,
                      uint16_t base);

/* Next byte and store address, advancing the position. Returns false when
 * the transfer is complete. */
bool action_load_next(action_load_t *a, uint8_t *byte, uint16_t *addr);

/* Apply the next operand patch into an encoded copy loop. Returns false when
 * complete. */
bool action_load_patch(action_load_t *a, uint8_t loop[7],
                       uint8_t byte_off, uint8_t addr_off);

/* Advance on the high operand fetch; completion requires the subsequent
 * BRA opcode fetch, after the final STA has finished. */
typedef enum { ACTION_NO_CHANGE, ACTION_PATCHED, ACTION_COMPLETE } action_event_t;
action_event_t action_load_read(action_load_t *a, uint8_t reg,
                                uint8_t loop[7], uint8_t byte_off,
                                uint8_t addr_off);

#endif /* GIZMO_ACTION_H */
