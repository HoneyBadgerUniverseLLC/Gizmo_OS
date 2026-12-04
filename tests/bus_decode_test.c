/* Host test for the RIA bus decode layer. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "../firmware/ria/bus_decode.h"

static uint32_t word(bool cs, bool rwb, uint8_t data, uint8_t reg)
{
    return ((uint32_t)cs << PIN_CS) | ((uint32_t)rwb << PIN_RWB) |
           ((uint32_t)data << PIN_DATA_BASE) |
           ((uint32_t)reg << PIN_ADDR_BASE);
}

int main(void)
{
    ria_bus_sample_t sample;

    /* A write to $FFE1: CS asserted, RWB low, data 0x5A, register 1. */
    sample = ria_bus_decode(word(true, false, 0x5A, 0x01));
    assert(sample.cs && !sample.rwb);
    assert(sample.data == 0x5A);
    assert(sample.reg == 0x01);
    assert(ria_bus_is_write(&sample));
    assert(!ria_bus_is_read(&sample));

    /* A read of $FFE0: CS asserted, RWB high. */
    sample = ria_bus_decode(word(true, true, 0x00, 0x00));
    assert(sample.cs && sample.rwb);
    assert(ria_bus_is_read(&sample));
    assert(!ria_bus_is_write(&sample));

    /* Outside the window: CS low. */
    sample = ria_bus_decode(word(false, false, 0xAA, 0x1F));
    assert(!sample.cs);
    assert(!ria_bus_is_write(&sample));
    assert(!ria_bus_is_read(&sample));

    /* Address field is masked to 5 bits. */
    sample = ria_bus_decode(word(true, false, 0, 0xFF));
    assert(sample.reg == 0x1F);

    /* Packing a data byte sets only the D0-D7 bits. */
    assert(ria_bus_pack_data(0xA5) == ((uint32_t)0xA5 << PIN_DATA_BASE));

    puts("Bus decode tests passed");
    return 0;
}
