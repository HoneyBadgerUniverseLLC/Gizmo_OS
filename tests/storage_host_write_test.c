/* Host test for the MSC write path, compiled with GIZMO_STORAGE_WRITE.
 *
 * The read-only build never links this; here the mock records the submitted
 * direction so a read cannot be mistaken for a write, and every failure
 * mode of the read path is required to hold for writes too.
 */
#include "storage_host.h"
#include <pico/stdlib.h>
#include <tusb.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint32_t now = 0, count = 10000;
static bool ready = true, submit = true;
static enum { GOOD, FAILED, RESIDUE, TIMEOUT, REMOVE } mode;
static tuh_msc_complete_cb_t callback;
static uintptr_t arg;
static uint8_t addr, *buffer;
static bool last_write;
static uint32_t last_lba;
static unsigned writes;

absolute_time_t make_timeout_time_ms(uint32_t ms) { return now + ms; }
bool time_reached(absolute_time_t deadline) { return now >= deadline; }
uint32_t tuh_msc_get_block_size(uint8_t a, uint8_t l) { (void)a; (void)l; return 512; }
uint32_t tuh_msc_get_block_count(uint8_t a, uint8_t l) { (void)a; (void)l; return count; }
bool tuh_msc_ready(uint8_t a) { (void)a; return ready; }

static bool submit_transfer(uint8_t a, void *b, uint32_t lba, uint16_t n,
                            tuh_msc_complete_cb_t cb, uintptr_t u, bool write) {
    assert(n == 1 && lba < count);
    last_write = write;
    last_lba = lba;
    if (write) ++writes;
    if (!submit) return false;
    addr = a; buffer = b; callback = cb; arg = u;
    return true;
}

bool tuh_msc_read10(uint8_t a, uint8_t l, void *b, uint32_t lba, uint16_t n,
                    tuh_msc_complete_cb_t cb, uintptr_t u) {
    (void)l;
    return submit_transfer(a, b, lba, n, cb, u, false);
}

bool tuh_msc_write10(uint8_t a, uint8_t l, void *b, uint32_t lba, uint16_t n,
                     tuh_msc_complete_cb_t cb, uintptr_t u) {
    (void)l;
    return submit_transfer(a, b, lba, n, cb, u, true);
}

static void finish(void) {
    mock_csw_t csw = { .status = mode == FAILED ? 1 : 0,
                       .data_residue = mode == RESIDUE ? 1 : 0 };
    tuh_msc_complete_data_t data = { .csw = &csw, .user_arg = arg };
    callback(addr, &data);
}

void tuh_task_ext(uint32_t ms, bool wait) {
    (void)ms; (void)wait; now += 100;
    if (mode == REMOVE) tuh_msc_umount_cb(addr);
    else if (mode != TIMEOUT) finish();
}

int main(void) {
    uint8_t payload[512];
    memset(payload, 0x5a, sizeof payload);
    tuh_msc_mount_cb(1);
    assert(storage_host_sectors() == count);
    uint32_t gen = storage_host_generation();

    /* A write goes out as a write, with the caller's bytes copied in. */
    mode = GOOD;
    assert(storage_host_write(NULL, gen, 42, payload));
    assert(last_write && last_lba == 42);
    assert(buffer[0] == 0x5a && buffer[511] == 0x5a);

    /* A read still goes out as a read. */
    uint8_t out[512];
    assert(storage_host_read(NULL, 42, out));
    assert(!last_write);

    /* Stale generation tokens are refused before any transfer. */
    unsigned before = writes;
    assert(!storage_host_write(NULL, gen + 1, 43, payload));
    assert(writes == before);
    tuh_msc_umount_cb(1);
    tuh_msc_mount_cb(1);
    assert(!storage_host_write(NULL, gen, 43, payload));
    assert(writes == before);

    gen = storage_host_generation();

    /* Failure modes: none may report success. */
    mode = FAILED;
    assert(!storage_host_write(NULL, gen, 10, payload));
    mode = RESIDUE;
    assert(!storage_host_write(NULL, gen, 11, payload));
    mode = TIMEOUT;
    assert(!storage_host_write(NULL, gen, 12, payload));
    unsigned stalled = writes;
    mode = GOOD;
    assert(!storage_host_write(NULL, gen, 13, payload));
    assert(writes == stalled); /* buffer still quarantined */
    finish();
    assert(storage_host_write(NULL, gen, 14, payload));

    /* Removal invalidates the token and blocks further writes. */
    mode = REMOVE;
    assert(!storage_host_write(NULL, gen, 15, payload));
    assert(!storage_host_sectors());
    tuh_msc_mount_cb(1);
    mode = GOOD;
    assert(storage_host_write(NULL, storage_host_generation(), 16, payload));

    /* Out of range and null data are refused. */
    assert(!storage_host_write(NULL, storage_host_generation(), count, payload));
    assert(!storage_host_write(NULL, storage_host_generation(), 0, NULL));

    puts("PASS MSC write: direction, generation, failure modes, removal, bounds");
    return 0;
}
