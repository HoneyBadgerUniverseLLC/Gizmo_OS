#include "storage_host.h"
#include <pico/stdlib.h>
#include <tusb.h>
#include <string.h>

static uint8_t device;
static uint32_t sectors;
static bool pending, succeeded, expired;
static uint32_t generation;
static uint8_t sector[FAT_RO_SECTOR_SIZE] __attribute__((aligned(4)));

void tuh_msc_mount_cb(uint8_t addr) {
    if (device || tuh_msc_get_block_size(addr, 0) != FAT_RO_SECTOR_SIZE)
        return;
    uint32_t count = tuh_msc_get_block_count(addr, 0);
    if (!count) return;
    device = addr;
    sectors = count;
    ++generation;
}

void tuh_msc_umount_cb(uint8_t addr) {
    if (addr != device) return;
    device = 0;
    sectors = 0;
    ++generation;
    pending = false;
    succeeded = false;
    expired = false;
}

static bool complete(uint8_t addr, const tuh_msc_complete_data_t *data) {
    if (addr != device || data->user_arg != generation || !pending)
        return true;
    succeeded = !expired && data->csw &&
        data->csw->status == MSC_CSW_STATUS_PASSED &&
        data->csw->data_residue == 0;
    pending = false;
    expired = false;
    return true;
}

uint32_t storage_host_sectors(void) { return sectors; }

uint32_t storage_host_generation(void) { return generation; }

bool storage_host_read_generation(void *ctx, uint32_t value,
                                  uint32_t lba, uint8_t *out) {
    (void)ctx;
    return storage_host_read((void *)(uintptr_t)value, lba, out);
}

/* One bounded single-sector transfer in either direction. The static buffer
 * is always the DMA target, so a timed-out transfer keeps it quarantined
 * until it completes or the medium is removed. */
static bool transfer(uint32_t lba, bool writing) {
    if (!device || lba >= sectors || pending || !tuh_msc_ready(device))
        return false;
    uint32_t started_generation = generation;
    succeeded = false;
    expired = false;
    pending = true;
#ifdef GIZMO_STORAGE_WRITE
    bool submitted = writing
        ? tuh_msc_write10(device, 0, sector, lba, 1, complete, generation)
        : tuh_msc_read10(device, 0, sector, lba, 1, complete, generation);
#else
    (void)writing;
    bool submitted = tuh_msc_read10(device, 0, sector, lba, 1, complete, generation);
#endif
    if (!submitted) {
        pending = false;
        return false;
    }
    absolute_time_t deadline = make_timeout_time_ms(750);
    while (pending && generation == started_generation) {
        tuh_task_ext(0, false);
        if (pending && time_reached(deadline)) {
            /* Keep the static DMA buffer quarantined until completion or
             * disconnect. Never allow an in-flight transfer to overwrite
             * the caller's memory after the timeout. */
            expired = true;
            return false;
        }
    }
    return generation == started_generation && succeeded;
}

bool storage_host_read(void *ctx, uint32_t lba, uint8_t *out) {
    if (ctx && (uintptr_t)ctx != generation) return false;
    if (!out || !transfer(lba, false)) return false;
    memcpy(out, sector, sizeof sector);
    return true;
}

#ifdef GIZMO_STORAGE_WRITE
bool storage_host_write(void *ctx, uint32_t generation_token, uint32_t lba,
                        const uint8_t *in) {
    if (!in || (ctx && (uintptr_t)ctx != generation)) return false;
    if ((uintptr_t)generation_token != generation) return false;
    /* Do not modify the shared DMA buffer while a timed-out transfer owns it. */
    if (pending || !device || lba >= sectors || !tuh_msc_ready(device)) return false;
    memcpy(sector, in, sizeof sector);
    return transfer(lba, true);
}
#endif

fat_ro_result_t storage_host_mount(fat_ro_t *fs) {
    if (!fs) return FAT_RO_IO;
    if (!device) { memset(fs, 0, sizeof *fs); return FAT_RO_IO; }
    return fat_ro_mount(fs, storage_host_read, (void *)(uintptr_t)generation, sectors);
}
