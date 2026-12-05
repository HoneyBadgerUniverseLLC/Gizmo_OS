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
#define DIR_PIO pio0
#define DIR_SM 1
#define READ_PIO pio0
#define READ_SM 3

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

void ria_bus_start_phi2(uint32_t sys_khz, uint16_t freq_khz)
{
    uint16_t div_int;
    uint8_t div_frac;
    phi2_quantize(freq_khz, sys_khz, &div_int, &div_frac);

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

void ria_bus_dir_init(void)
{
    uint offset = pio_add_program(DIR_PIO, &ria_bus_dir_program);
    pio_sm_config config = ria_bus_dir_program_get_default_config(offset);
    /* CS and RWB arrive as the low two bits of the shifted word. */
    sm_config_set_in_pins(&config, RIA_CS_PIN);
    sm_config_set_in_shift(&config, false, false, 0);
    sm_config_set_in_pin_count(&config, 2);
    sm_config_set_out_pins(&config, RIA_DATA_PIN_BASE, 8);
    sm_config_set_out_shift(&config, true, false, 0);
    sm_config_set_out_pin_count(&config, 8);
    sm_config_set_jmp_pin(&config, CPU_PHI2_PIN);
    for (uint pin = RIA_DATA_PIN_BASE; pin < RIA_DATA_PIN_BASE + 8; pin++)
        pio_gpio_init(DIR_PIO, pin);
    pio_sm_init(DIR_PIO, DIR_SM, offset, &config);
    /* Y = 0: the data bus starts high impedance. */
    pio_sm_exec_wait_blocking(DIR_PIO, DIR_SM, pio_encode_set(pio_y, 0));
    pio_sm_set_enabled(DIR_PIO, DIR_SM, true);
}

void ria_bus_read_serve_init(void)
{
    uint offset = pio_add_program(READ_PIO, &ria_read_serve_program);
    pio_sm_config config = ria_read_serve_program_get_default_config(offset);
    sm_config_set_in_pins(&config, RIA_ADDR_PIN_BASE);
    sm_config_set_in_shift(&config, false, false, 5);
    sm_config_set_out_pins(&config, RIA_DATA_PIN_BASE, 8);
    sm_config_set_out_shift(&config, true, false, 0);
    sm_config_set_out_pin_count(&config, 8);
    for (uint pin = RIA_DATA_PIN_BASE; pin < RIA_DATA_PIN_BASE + 8; pin++)
        pio_gpio_init(READ_PIO, pin);
    pio_sm_init(READ_PIO, READ_SM, offset, &config);
    pio_sm_set_enabled(READ_PIO, READ_SM, true);
}

bool ria_bus_read_poll(uint8_t (*reg_read)(void *ctx, uint8_t reg), void *ctx)
{
    bool served = false;
    while (!pio_sm_is_rx_fifo_empty(READ_PIO, READ_SM))
    {
        uint8_t reg = (uint8_t)(pio_sm_get(READ_PIO, READ_SM) & 0x1F);
        pio_sm_put(READ_PIO, READ_SM, reg_read(ctx, reg));
        served = true;
    }
    return served;
}
