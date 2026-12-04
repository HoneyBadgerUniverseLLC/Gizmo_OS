/* GizmoOS RIA bus decode implementation. See bus_decode.h. */
#include "bus_decode.h"

ria_bus_sample_t ria_bus_decode(uint32_t pins)
{
    ria_bus_sample_t sample;
    sample.cs = (pins >> PIN_CS) & 1u;
    sample.rwb = (pins >> PIN_RWB) & 1u;
    sample.data = (uint8_t)(pins >> PIN_DATA_BASE);
    sample.reg = (uint8_t)((pins >> PIN_ADDR_BASE) & ((1u << PIN_ADDR_COUNT) - 1u));
    return sample;
}

bool ria_bus_is_write(const ria_bus_sample_t *sample)
{
    return sample->cs && !sample->rwb;
}

bool ria_bus_is_read(const ria_bus_sample_t *sample)
{
    return sample->cs && sample->rwb;
}

uint32_t ria_bus_pack_data(uint8_t data)
{
    return (uint32_t)data << PIN_DATA_BASE;
}
