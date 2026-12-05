#ifndef GIZMO_STORAGE_HOST_H
#define GIZMO_STORAGE_HOST_H
#include "fat_ro.h"
/* Call from the USB-host main loop only, never from a TinyUSB callback.
 * LUN 0, first supported 512-byte device; no media writes. */
uint32_t storage_host_sectors(void);
/* NULL ctx means current medium; FAT mount uses an opaque generation token. */
bool storage_host_read(void *ctx, uint32_t lba, uint8_t *out);
/* Storage ABI v1 media callbacks: generation invalidates a stale mount. */
uint32_t storage_host_generation(void);
bool storage_host_read_generation(void *ctx, uint32_t generation,
                                  uint32_t lba, uint8_t *out);
fat_ro_result_t storage_host_mount(fat_ro_t *fs);
#endif
