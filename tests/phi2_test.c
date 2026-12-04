/* Host test for the RIA PHI2 divider math. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "../firmware/ria/phi2.h"

static void check_quantize(uint16_t freq, uint32_t sys_khz,
                           uint16_t want_int, uint8_t want_frac,
                           uint16_t want_achieved)
{
    uint16_t div_int;
    uint8_t div_frac;
    uint16_t achieved = phi2_quantize(freq, sys_khz, &div_int, &div_frac);
    assert(div_int == want_int);
    assert(div_frac == want_frac);
    assert(achieved == want_achieved);
}

int main(void)
{
    /* 8 MHz from 256 MHz: divider 1.0, 1:32 ratio. */
    check_quantize(8000, 256000, 1, 0, 8000);
    /* 1 MHz: divider 8.0. */
    check_quantize(1000, 256000, 8, 0, 1000);
    /* 250 kHz: divider 32.0. */
    check_quantize(250, 256000, 32, 0, 250);

    /* A non-integer divider must still round to the nearest representable
     * rate and stay within one kHz of the request. */
    uint16_t div_int;
    uint8_t div_frac;
    uint16_t achieved = phi2_quantize(6000, 256000, &div_int, &div_frac);
    assert(div_int == 1);
    assert(div_frac != 0);
    assert(achieved >= 5900 && achieved <= 6100);

    /* Range clamping. */
    uint16_t rate = 100;
    assert(phi2_check_khz(&rate));
    assert(rate == PHI2_MIN_KHZ);
    rate = 0xFFFF;
    assert(phi2_check_khz(&rate));
    assert(rate == PHI2_MAX_KHZ);

    puts("PHI2 divider math tests passed");
    return 0;
}
