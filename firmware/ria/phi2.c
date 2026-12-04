/* GizmoOS RIA PHI2 divider math. Pure C, host-tested unchanged. */
#include "phi2.h"

uint16_t phi2_quantize(uint16_t freq_khz, uint32_t sys_khz,
                       uint16_t *div_int, uint8_t *div_frac)
{
    /* clkdiv = sys_khz / ratio / freq_khz. The PIO divider is 16.8 fixed
     * point: an integer part and an 8-bit fractional part. */
    uint32_t scaled = sys_khz / PHI2_CLOCK_RATIO;
    uint32_t numerator = scaled * 256u;
    uint32_t denominator = (uint32_t)freq_khz;
    uint32_t clkdiv_256 = numerator / denominator;

    uint16_t integer = (uint16_t)(clkdiv_256 >> 8);
    uint8_t fraction = (uint8_t)(clkdiv_256 & 0xFF);
    /* Clamp: the integer part must fit in 16 bits and be at least 1. */
    if (integer == 0)
    {
        integer = 1;
        fraction = 0;
    }

    uint32_t achieved = scaled * 256u / ((uint32_t)integer * 256u + fraction);
    if (div_int)
        *div_int = integer;
    if (div_frac)
        *div_frac = fraction;
    return (uint16_t)achieved;
}

bool phi2_check_khz(uint16_t *freq_khz)
{
    if (*freq_khz < PHI2_MIN_KHZ)
        *freq_khz = PHI2_MIN_KHZ;
    else if (*freq_khz > PHI2_MAX_KHZ)
        *freq_khz = PHI2_MAX_KHZ;
    return true;
}
