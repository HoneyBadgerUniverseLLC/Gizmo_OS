/* Compile the real diagnostic cycle implementation against a GPIO mock.
 * This checks operation order and ownership, not nanosecond timing. */
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include "../firmware/ria/bus.h"
#include "../firmware/ria/bus_decode.h"
#define MASK (0xFFu << RIA_DATA_PIN_BASE)
static bool high, data_out, data_set, clock_out, cs, rwb;
static unsigned rises, falls, reads, writes, samples, waits, wait_total;
static uint8_t reg, input, output;
void gpio_put(unsigned pin, bool value) {
    assert(pin == CPU_PHI2_PIN);
    if (value) { assert(!high && !data_out && clock_out); ++rises; }
    else if (high) { assert(data_out == (cs && rwb)); ++falls; }
    high = value;
}
void gpio_set_dir(unsigned pin, bool out) {
    assert(pin == CPU_PHI2_PIN && !high && out); clock_out = true;
}
void gpio_set_dir_in_masked(uint32_t mask) {
    assert(mask == MASK && !high); data_out = false;
}
void gpio_set_dir_out_masked(uint32_t mask) {
    assert(mask == MASK && high && cs && rwb && data_set && !data_out); data_out = true;
}
void gpio_put_masked(uint32_t mask, uint32_t value) {
    assert(mask == MASK && !(value & ~MASK));
    assert(high && !data_out && cs && rwb);
    data_set = true; output = (uint8_t)(value >> RIA_DATA_PIN_BASE);
}
uint32_t gpio_get_all(void) {
    assert(high && !data_out); ++samples;
    return ((uint32_t)cs << PIN_CS) | ((uint32_t)rwb << PIN_RWB) |
           ((uint32_t)reg << PIN_ADDR_BASE) | ((uint32_t)input << PIN_DATA_BASE);
}
void busy_wait_us_32(uint32_t us) {
#ifdef GIZMO_FAST_PACED
    const unsigned settle = 1;
#else
    const unsigned settle = 2;
#endif
    assert(waits < 4);
    assert(us == (waits == 3 ? 1 : settle));
    assert(high == (waits == 1 || waits == 2));
    ++waits;
    wait_total += us;
}
static uint8_t read_reg(void *ctx, uint8_t address) {
    assert(ctx == &reg && high && !data_out && address == reg && cs && rwb);
    ++reads; return (uint8_t)(address ^ 0xA5);
}
static void write_reg(void *ctx, uint8_t address, uint8_t value) {
    assert(ctx == &reg && !high && !data_out && address == reg && cs && !rwb);
    assert(value == input); ++writes;
}
int main(void) {
    ria_bus_paced_init();
    assert(clock_out && !high && !data_out);
    for (unsigned c = 0; c < 2; ++c)
        for (unsigned r = 0; r < 2; ++r)
            for (unsigned a = 0; a < 32; ++a) {
                cs = c; rwb = r; reg = (uint8_t)a; input = (uint8_t)(a ^ 0x5A);
                reads = writes = samples = waits = wait_total = 0; data_set = false;
                ria_bus_paced_step(read_reg, write_reg, &reg);
                assert(!high && !data_out && rises == falls);
                assert(waits == 4);
#ifdef GIZMO_FAST_PACED
                assert(wait_total == 4);
#else
                assert(wait_total == 7);
#endif
                assert(reads == (unsigned)(cs && rwb));
                assert(writes == (unsigned)(cs && !rwb));
                assert(samples == (unsigned)(1 + (cs && !rwb)));
                assert(data_set == (cs && rwb));
                if (reads) assert(output == (uint8_t)(reg ^ 0xA5));
            }
    assert(rises == 128 && falls == 128);
    puts("PASS: 128 paced bus cases; clock, data ownership, read/write callback order");
    return 0;
}
