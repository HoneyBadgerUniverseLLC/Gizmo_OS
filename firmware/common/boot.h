/* GizmoOS RIA boot orchestrator.
 *
 * Runs the safe startup sequence as one step per main-loop pass so the
 * console and USB stay responsive while the machine boots. The sequence is
 * exactly the acceptance milestone: high impedance and RESB held low, wait
 * for board verification, enable the bus, load and verify the kernel image,
 * program the reset vector, release reset, then run.
 *
 * Hardware-independent: the bus and image source are callbacks, so the same
 * code runs on the Pico and in the host test.
 */
#ifndef GIZMO_BOOT_H
#define GIZMO_BOOT_H

#include "ria_core.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    BOOT_SAFE,        /* RESB low, all bus lines high impedance */
    BOOT_WAIT_BOARD,  /* waiting for board configuration verification */
    BOOT_LOAD,        /* writing the kernel image and verifying each byte */
    BOOT_VECTOR,      /* programming the reset vector */
    BOOT_RUNNING,     /* reset released, the 65C02 is executing */
    BOOT_FAILED,
} boot_phase_t;

typedef enum {
    BOOT_OK = 0,
    BOOT_ERR_NOT_VERIFIED,
    BOOT_ERR_LOAD_FAILED,
    BOOT_ERR_VERIFY_FAILED,
    BOOT_ERR_VECTOR_UNSET,
    BOOT_ERR_IMAGE_TOO_LARGE,
} boot_result_t;

/* Board verification: true only when the exact board identity and revision
 * are confirmed. Until then every bus line stays high impedance. */
typedef bool (*boot_board_verified)(void *ctx);

/* Kernel image source: fill up to capacity bytes, return the count read.
 * Returning 0 ends the image. The caller bounds the total size. */
typedef size_t (*boot_image_read)(void *ctx, uint8_t *buf, size_t capacity);

/* Bus access for load and verify, while RESB is held low. */
typedef void (*boot_bus_write)(void *ctx, uint16_t addr, uint8_t byte);
typedef uint8_t (*boot_bus_read)(void *ctx, uint16_t addr);

#define BOOT_IMAGE_MAX (0x10000 - 0x0200)

typedef struct {
    boot_board_verified board_verified;
    boot_image_read image_read;
    boot_bus_write bus_write;
    boot_bus_read bus_read;
    void *ctx;
} boot_cb_t;

typedef struct {
    boot_phase_t phase;
    boot_result_t result;
    uint16_t reset_vector;
    size_t bytes_loaded;
    boot_cb_t cb;
} boot_state_t;

/* Enter the safe state and get ready to boot. */
void boot_init(boot_state_t *boot, const boot_cb_t *cb);

/* Advance the boot sequence. Returns true when RUNNING. */
bool boot_task(boot_state_t *boot, ria_core_t *core);

#endif /* GIZMO_BOOT_H */
