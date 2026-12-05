/* One PIO state machine owns PHI2; SIO retains data-bus ownership.
 * No free-running clock: the SM waits low for a bounded burst request,
 * pauses high for a selected register, and finishes low after the hold. */
#include "bus.h"
#include "bus_decode.h"
#include "paced_burst.pio.h"
#include <hardware/clocks.h>
#include <hardware/pio.h>
#include <pico/stdlib.h>

#define DATA_MASK (0xFFu << RIA_DATA_PIN_BASE)
#define BURST_PIO pio0
#define BURST_SM 0
/* Same tested handshake and PIO instruction stream, shorter timed phases.
 * Profile 2 remains a separate, opt-in read-only bench image. */
#ifdef GIZMO_PIO_PROFILE2
#define BURST_SM_HZ 16000000u
#else
#define BURST_SM_HZ 8000000u
#endif

void ria_bus_pio_init(void)
{
    pio_sm_claim(BURST_PIO, BURST_SM);
    uint offset = pio_add_program(BURST_PIO, &paced_burst_program);
    pio_sm_config config = paced_burst_program_get_default_config(offset);
    sm_config_set_sideset_pins(&config, CPU_PHI2_PIN);
    sm_config_set_in_pins(&config, 0);
    sm_config_set_jmp_pin(&config, RIA_CS_PIN);
    sm_config_set_out_shift(&config, true, false, 32);
    /* Round up the divider so the SM never exceeds its profile rate. */
    uint32_t div256 = (uint32_t)(((uint64_t)clock_get_hz(clk_sys) * 256u +
                               BURST_SM_HZ - 1u) / BURST_SM_HZ);
    sm_config_set_clkdiv_int_frac(&config, div256 >> 8, div256 & 255u);
    gpio_set_dir_in_masked(DATA_MASK);
    pio_sm_init(BURST_PIO, BURST_SM, offset, &config);
    pio_sm_set_pins_with_mask(BURST_PIO, BURST_SM, 0, 1u << CPU_PHI2_PIN);
    pio_sm_set_consecutive_pindirs(BURST_PIO, BURST_SM, CPU_PHI2_PIN, 1, true);
    pio_gpio_init(BURST_PIO, CPU_PHI2_PIN);
    pio_sm_set_enabled(BURST_PIO, BURST_SM, true);
}

void ria_bus_pio_burst(unsigned count, ria_bus_read_cb read_cb,
                       ria_bus_write_cb write_cb, void *ctx)
{
    if (!count || count > 32) return;
    pio_sm_put_blocking(BURST_PIO, BURST_SM, count - 1u);
    uint32_t first = pio_sm_get_blocking(BURST_PIO, BURST_SM);
    if (!first) return;
    ria_bus_sample_t sample = ria_bus_decode(first);
    bool reading = ria_bus_is_read(&sample);
    bool writing = ria_bus_is_write(&sample);
    if (reading)
    {
        gpio_put_masked(DATA_MASK, ria_bus_pack_data(read_cb(ctx, sample.reg)));
        gpio_set_dir_out_masked(DATA_MASK);
    }
    pio_sm_put_blocking(BURST_PIO, BURST_SM, 0);
    uint32_t last = pio_sm_get_blocking(BURST_PIO, BURST_SM);
    /* The SM has completed its falling-edge hold. It cannot raise PHI2
     * again until the next call, so data is released before any next cycle. */
    if (reading) gpio_set_dir_in_masked(DATA_MASK);
    if (writing) write_cb(ctx, sample.reg, ria_bus_decode(last).data);
}
