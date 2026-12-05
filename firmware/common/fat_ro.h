/* Read-only FAT16/FAT32 root-directory reader for native GizmoOS. */
#ifndef GIZMO_FAT_RO_H
#define GIZMO_FAT_RO_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FAT_RO_SECTOR_SIZE 512u
typedef bool (*fat_ro_read_sector)(void *ctx, uint32_t lba, uint8_t *out);
typedef enum {
    FAT_RO_OK, FAT_RO_END, FAT_RO_IO, FAT_RO_FORMAT, FAT_RO_RANGE,
    FAT_RO_NOT_FOUND, FAT_RO_UNSUPPORTED
} fat_ro_result_t;
typedef struct {
    fat_ro_read_sector read;
    void *ctx;
    uint32_t sectors, base, fat, root, data, clusters, root_cluster;
    uint32_t fat_sectors; /* size of one FAT, in sectors */
    uint8_t fat_count;
    uint16_t root_entries;
    uint8_t spc, bits;
    bool mounted;
    uint8_t buf[FAT_RO_SECTOR_SIZE];
    /* Directory sectors are cached: one call per entry otherwise re-reads
     * the same sector sixteen times, which exhausts a command budget on a
     * real root directory. */
    uint8_t dirbuf[FAT_RO_SECTOR_SIZE];
    uint32_t dir_lba;
    bool dir_valid;
} fat_ro_t;
typedef struct {
    char name[13]; /* ASCII 8.3 name, with optional dot */
    uint32_t cluster, size;
    uint8_t attr;
} fat_ro_entry_t;
typedef struct {
    uint32_t cluster, sector, offset, steps, index;
    bool ended, fixed_root;
} fat_ro_dir_t;

/* Caller supplies the media size in 512-byte logical sectors. */
fat_ro_result_t fat_ro_mount(fat_ro_t *fs, fat_ro_read_sector read,
                             void *ctx, uint32_t sectors);
void fat_ro_root(const fat_ro_t *fs, fat_ro_dir_t *dir);
fat_ro_result_t fat_ro_open_dir(const fat_ro_t *fs, const fat_ro_entry_t *entry, fat_ro_dir_t *dir);
fat_ro_result_t fat_ro_next(fat_ro_t *fs, fat_ro_dir_t *dir,
                            fat_ro_entry_t *entry);
fat_ro_result_t fat_ro_find(fat_ro_t *fs, const char *name,
                            fat_ro_entry_t *entry);
/* Read up to len bytes of a regular file. On error, got reports the prefix
 * already copied. Caller must not alias out with fs->buf. */
fat_ro_result_t fat_ro_read(fat_ro_t *fs, const fat_ro_entry_t *entry,
                            uint32_t offset, uint8_t *out, size_t len,
                            size_t *got);
#endif
