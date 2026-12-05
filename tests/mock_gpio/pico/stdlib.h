#ifndef GIZMO_TEST_GPIO_H
#define GIZMO_TEST_GPIO_H
#include <stdint.h>
#include <stdbool.h>
#define GPIO_OUT true
void gpio_put(unsigned pin, bool value);
void gpio_set_dir(unsigned pin, bool out);
void gpio_set_dir_in_masked(uint32_t mask);
void gpio_set_dir_out_masked(uint32_t mask);
void gpio_put_masked(uint32_t mask, uint32_t value);
uint32_t gpio_get_all(void);
void busy_wait_us_32(uint32_t us);
#endif
