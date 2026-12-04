/* GizmoOS RIA bus implementation. Safe startup plus the write-capture
 * machine; the read-serve and direction machines are the next increment. */
#include "bus.h"
#include "phi2.h"
#include "phi2.pio.h"
#include "bus.pio.h"

#include <hardware/pio.h>
#include <pico/stdlib.h>

#define PHI2_PIO pio0
#define PHI2_SM 0
#define WRITE_PIO pio0
#define WRITE_SM 2

static volatile bool reset_held = true;

void ria_bus_safe_start(void)
{
    /* Hold the CPU in reset before anything else is configured. */
    gpio_init(CPU_RESB_PIN);
    gpio_put(CPU_RESB_PIN, false);
    gpio_set_dir(CPU_RESB_PIN, GPIO_OUT);
    reset_held = true;

    /* Every other bus line starts high impedance (input). IRQB is open
     * drain; its idle level is held by the board pull-up. */
    for (uint pin = RIA_CS_PIN; pin < RIA_CS_PIN + 16; pin++)
    {
        gpio_init(pin);
        gpio_set_dir(pin, GPIO_IN);
    }
    gpio_init(CPU_PHI2_PIN);
    gpio_set_dir(CPU_PHI2_PIN, GPIO_IN);
    gpio_init(CPU_IRQB_PIN);
    gpio_set_dir(CPU_IRQB_PIN, GPIO_IN);
    gpio_pull_up(CPU_IRQB_PIN);
}

void ria_bus_start_phi2(uint32_t sys_khz)
{
    uint16_t div_int;
    uint8_t div_frac;
    phi2_quantize(PHI2_DEFAULT_KHZ, sys_khz, &div_int, &div_frac);

    uint offset = pio_add_program(PHI2_PIO, &phi2_program);
    pio_sm_config config = phi2_program_get_default_config(offset);
    sm_config_set_set_pins(&config, CPU_PHI2_PIN, 1);
    sm_config_set_clkdiv_int_frac(&config, div_int, div_frac);

    pio_gpio_init(PHI2_PIO, CPU_PHI2_PIN);
    pio_sm_set_consecutive_pindirs(PHI2_PIO, PHI2_SM, CPU_PHI2_PIN, 1, true);
    pio_sm_init(PHI2_PIO, PHI2_SM, offset, &config);
    pio_sm_set_enabled(PHI2_PIO, PHI2_SM, true);
}

void ria_bus_assert_reset(void)
{
    reset_held = true;
    gpio_put(CPU_RESB_PIN, false);
}

void ria_bus_release_reset(void)
{
    reset_held = false;
    gpio_put(CPU_RESB_PIN, true);
}

bool ria_bus_reset_held(void)
{
    return reset_held;
}

void ria_bus_write_capture_init(void)
{
    uint offset = pio_add_program(WRITE_PIO, &ria_write_capture_program);
    pio_sm_config config = ria_write_capture_program_get_default_config(offset);
    sm_config_set_in_pins(&config, 0);
    sm_config_set_in_shift(&config, true, false, 32);
    pio_sm_init(WRITE_PIO, WRITE_SM, offset, &config);
    pio_sm_set_enabled(WRITE_PIO, WRITE_SM, true);
}

bool ria_bus_poll_write(uint32_t *pins)
{
    if (pio_sm_is_rx_fifo_empty(WRITE_PIO, WRITE_SM))
        return false;
    *pins = pio_sm_get(WRITE_PIO, WRITE_SM);
    return true;
}
