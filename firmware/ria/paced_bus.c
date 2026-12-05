/* Software-paced diagnostic bus. Physical timing requires bench qualification. */
#include "bus.h"
#include "bus_decode.h"
#include <pico/stdlib.h>

#define DATA_MASK (0xFFu << RIA_DATA_PIN_BASE)

/* Keep the original profile as the default. The bench-only fast profile
 * halves the three settling delays but retains a full microsecond of
 * falling-edge data hold. No free-running clock or overclocking. */
#ifdef GIZMO_FAST_PACED
#define SETTLE_US 1u
#else
#define SETTLE_US 2u
#endif
#define HOLD_US 1u


void ria_bus_paced_init(void)
{
    /* SIO owns the clock and data bus in this mode; PIO is not started. */
    gpio_put(CPU_PHI2_PIN, false);
    gpio_set_dir(CPU_PHI2_PIN, GPIO_OUT);
    gpio_set_dir_in_masked(DATA_MASK);
}

void ria_bus_paced_step(ria_bus_read_cb read_cb, ria_bus_write_cb write_cb,
                        void *ctx)
{
    /* The low phase is extended freely between calls. Read selection and
     * address are sampled during the high phase, as in the PIO reference. */
    busy_wait_us_32(SETTLE_US);
    gpio_put(CPU_PHI2_PIN, true);
    busy_wait_us_32(SETTLE_US);
    ria_bus_sample_t sample = ria_bus_decode(gpio_get_all());
    bool reading = ria_bus_is_read(&sample);
    bool writing = ria_bus_is_write(&sample);
    if (reading)
    {
        uint8_t value = read_cb(ctx, sample.reg);
        gpio_put_masked(DATA_MASK, ria_bus_pack_data(value));
        gpio_set_dir_out_masked(DATA_MASK);
    }
    busy_wait_us_32(SETTLE_US);
    if (writing)
        sample.data = ria_bus_decode(gpio_get_all()).data;
    gpio_put(CPU_PHI2_PIN, false);
    /* Hold the driven byte across the falling edge, then release it before
     * the next high phase. No data outputs are enabled on SRAM cycles. */
    busy_wait_us_32(HOLD_US);
    if (reading)
        gpio_set_dir_in_masked(DATA_MASK);
    if (writing)
        write_cb(ctx, sample.reg, sample.data);
}
