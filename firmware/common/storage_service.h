/* GizmoOS read-only storage service, storage ABI v1.
 *
 * The 65C02 reaches the service through one register-window byte and two
 * fixed 256-byte XRAM blocks. The bus callback only queues the command; the
 * RIA main loop runs storage_service_execute() outside any bus callback, so
 * a slow USB transfer never extends a bus phase.
 *
 * Register $FFE3 (RIA register 0x03):
 *   write  command opcode (0x01..0x05); the core marks the service busy
 *   read   bit 7 busy, bits 6..0 result of the last command
 *
 * Request block, XRAM $F000-$F0FF:
 *   +0    8.3 name, ASCII, NUL terminated within 13 bytes (LS/STAT/CAT)
 *   +13   LS: u16 LE first entry index
 *         CAT: u32 LE file offset
 *
 * Response block, XRAM $F100-$F1FF:
 *   +0    payload length 0..255
 *   +1..  payload
 *         INFO/MOUNT: one formatted status line ending in CRLF
 *         LS: one formatted directory line ending in CRLF
 *         STAT: one formatted entry line ending in CRLF
 *         CAT: u16 LE bytes consumed, u8 produced, then escaped text
 *
 * No writes to the medium are possible: the only media callback is a read.
 */
#ifndef GIZMO_STORAGE_SERVICE_H
#define GIZMO_STORAGE_SERVICE_H

#include "fat_ro.h"
#ifdef GIZMO_STORAGE_WRITE
#include "fat_rw.h"
#endif
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define STORAGE_REQ_ADDR 0xF000u
#define STORAGE_RESP_ADDR 0xF100u
#define STORAGE_BLOCK_SIZE 256u
#define STORAGE_NAME_MAX 13u
#define STORAGE_PATH_ADDR 32u
#define STORAGE_PATH_MAX 64u
#define STORAGE_DIR_DEPTH 4u
#define STORAGE_PAYLOAD_MAX (STORAGE_BLOCK_SIZE - 1)
#define STORAGE_CAT_HEADER 3u
#define STORAGE_READ_HEADER 2u /* u16 bytes consumed, then raw payload */
#define STORAGE_MAX_ENTRIES 512u
#define STORAGE_MAX_SECTOR_READS 256u
#define STORAGE_VERSION_MAJOR 1u
#define STORAGE_VERSION_MINOR 3u

typedef enum {
    STORAGE_OK = 0,
    STORAGE_NO_MEDIA = 1,
    STORAGE_NO_VOLUME = 2,
    STORAGE_NOT_FOUND = 3,
    STORAGE_IO = 4,
    STORAGE_RANGE = 5,
    STORAGE_BAD_REQUEST = 6,
    STORAGE_UNSUPPORTED = 7,
    STORAGE_END = 8,
    STORAGE_BUDGET = 9, /* directory scan exceeded the per-command read bound */
    STORAGE_IS_DIR = 10, /* CAT on a directory: list it instead of dumping it */
    STORAGE_EXISTS = 11, /* create/rename target already exists */
    STORAGE_FULL = 12    /* no free cluster for the requested file */
} storage_status_t;

typedef enum {
    STORAGE_CMD_INFO = 1,
    STORAGE_CMD_MOUNT = 2,
    STORAGE_CMD_LS = 3,
    STORAGE_CMD_CAT = 4,
    STORAGE_CMD_STAT = 5,
    STORAGE_CMD_WRITE = 6,  /* create a file from inline data */
    STORAGE_CMD_DELETE = 7,
    STORAGE_CMD_RENAME = 8,
    STORAGE_CMD_READ = 9,   /* raw bytes, no escaping: application loading */
    STORAGE_CMD_CD = 10, STORAGE_CMD_PWD = 11,
    STORAGE_CMD_PATH_STAT = 12, STORAGE_CMD_PATH_CAT = 13, STORAGE_CMD_PATH_READ = 14
} storage_command_t;

/* Inline payload for WRITE: name at +0, u16 length at +13, data at +15. */
#define STORAGE_WRITE_DATA_MAX 200u
#define STORAGE_MAX_SECTOR_WRITES 4096u

/* Media back end. generation must change whenever the medium is replaced or
 * removed; the mounted FAT volume is bound to the generation it was read
 * with, so a stale mount cannot read a replacement disk. */
typedef struct {
    uint32_t (*sectors)(void *ctx);
    uint32_t (*generation)(void *ctx);
    bool (*read)(void *ctx, uint32_t generation, uint32_t lba, uint8_t *out);
#ifdef GIZMO_STORAGE_WRITE
    /* Optional: present only when the build enables writes. NULL keeps the
     * volume read-only even if a write command arrives. */
    bool (*write)(void *ctx, uint32_t generation, uint32_t lba,
                  const uint8_t *in);
#endif
    void *ctx;
} storage_media_t;

typedef struct {
    uint8_t *xram;
    storage_media_t media;
    fat_ro_t fs;
    bool mounted;
    uint32_t mounted_generation;
    fat_ro_result_t mount_result;
    unsigned read_limit;   /* per-command bound; STORAGE_MAX_SECTOR_READS by default */
    unsigned reads_left;
    bool budget_hit;
#if !defined(GIZMO_STORAGE_WRITE) && !defined(GIZMO_STORAGE_NO_CACHE)
    /* Eight read-only sector slots. All invalidated on remount or media
     * change. No cache in the experimental writable firmware. */
    uint8_t cache_valid, cache_next;
    uint32_t cache_lba[8];
    uint8_t cache_data[8][FAT_RO_SECTOR_SIZE];
#endif


    /* Sequential listing cursor: one LS call advances one entry, so a large
     * root directory does not re-read every earlier entry for each line.
     * The cursor is discarded on remount or media change. */
    fat_ro_dir_t ls_dir;
    uint16_t ls_next;
    bool ls_valid;
    uint8_t cwd_depth;
    fat_ro_entry_t cwd[STORAGE_DIR_DEPTH];

#ifdef GIZMO_STORAGE_WRITE
    /* Write state is only present in write-enabled builds, so the read-only
     * candidate keeps exactly the same layout and image. */
    fat_rw_t rw;
    uint32_t rw_generation;
    bool rw_ready;
    unsigned writes_left;
#endif
} storage_service_t;

void storage_service_init(storage_service_t *svc, uint8_t *xram,
                          const storage_media_t *media);

/* Run one command from the request block and fill the response block.
 * Returns a storage_status_t value for the control register. Bounded: at
 * most STORAGE_MAX_SECTOR_READS media reads per command. */
uint8_t storage_service_execute(storage_service_t *svc, uint8_t command);

#endif /* GIZMO_STORAGE_SERVICE_H */
