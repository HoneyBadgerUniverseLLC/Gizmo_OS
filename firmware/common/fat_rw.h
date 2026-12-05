/* Safe, bounded FAT16/FAT32 write layer for native GizmoOS.
 *
 * Scope: create a file, delete a file and rename a file in the root
 * directory, using ASCII 8.3 names. No overwrite, no directories, no long
 * names, no truncation, no seek handles. Everything is bounded and
 * allocation-free.
 *
 * Crash and power-loss policy, chosen so a torn operation can only leak
 * clusters, never produce a file pointing at garbage or corrupt another
 * file's data:
 *
 *   create : write data clusters -> write FAT chain -> write directory entry
 *   delete : clear directory entry -> free clusters in the FAT
 *   rename : patch the name bytes in place
 *
 * A failure before the directory entry is written leaves unreferenced
 * clusters; a failure after it in delete leaves the same. `fat_rw_check`
 * detects the leaks. Nothing here overwrites an existing file, so a failed
 * create cannot destroy existing data.
 *
 * The device does not call this yet: the MSC transport has no write
 * command, so storage remains physically read-only until that exists and
 * is qualified separately.
 */
#ifndef GIZMO_FAT_RW_H
#define GIZMO_FAT_RW_H

#include "fat_ro.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Bounds. A 4 KiB cluster volume can create files up to 1 MiB; a 512-byte
 * cluster volume up to 128 KiB. */
#define FAT_RW_MAX_CLUSTERS 256u

typedef bool (*fat_rw_write_sector)(void *ctx, uint32_t lba,
                                    const uint8_t *data);

typedef enum {
    FAT_RW_OK = 0,
    FAT_RW_EXISTS,
    FAT_RW_NOT_FOUND,
    FAT_RW_FULL,
    FAT_RW_IO,
    FAT_RW_FORMAT,
    FAT_RW_RANGE,
    FAT_RW_UNSUPPORTED,
    FAT_RW_IS_DIR,
    FAT_RW_BAD_NAME
} fat_rw_result_t;

typedef struct {
    fat_ro_t fs;
    fat_rw_write_sector write;
    void *ctx;
    uint8_t sec[FAT_RO_SECTOR_SIZE];
    uint32_t chain[FAT_RW_MAX_CLUSTERS];
    unsigned writes;
    unsigned reads;
} fat_rw_t;

/* Mount a volume for read and write. Both callbacks are required. */
fat_rw_result_t fat_rw_mount(fat_rw_t *rw, fat_ro_read_sector read,
                             fat_rw_write_sector write, void *ctx,
                             uint32_t sectors);

/* Create a regular file. Fails with FAT_RW_EXISTS rather than overwriting. */
fat_rw_result_t fat_rw_create(fat_rw_t *rw, const char *name,
                              const uint8_t *data, uint32_t len);

/* Delete a regular file. Refuses directories. */
fat_rw_result_t fat_rw_delete(fat_rw_t *rw, const char *name);

/* Rename within the root directory. Refuses to overwrite. */
fat_rw_result_t fat_rw_rename(fat_rw_t *rw, const char *from, const char *to);

/* Consistency check: every allocated cluster belongs to exactly one file
 * chain and every chain length matches the recorded size. Reports leaked
 * clusters (allocated but unreferenced) through `leaked` when non-NULL. */
fat_rw_result_t fat_rw_check(fat_rw_t *rw, uint32_t *files, uint32_t *leaked);

#endif /* GIZMO_FAT_RW_H */
