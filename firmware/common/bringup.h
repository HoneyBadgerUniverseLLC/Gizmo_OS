#ifndef GIZMO_BRINGUP_H
#define GIZMO_BRINGUP_H
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include <stdio.h>
#define GIZMO_CORE_READY 0x47495a4du
/* Bench-only core test. No external GPIO or bus access. */
static void worker(void) {
    multicore_fifo_push_blocking(GIZMO_CORE_READY);
    for (;;) {
        uint32_t value=multicore_fifo_pop_blocking();
        multicore_fifo_push_blocking(value ^ GIZMO_CORE_READY);
    }
}
static void bringup(const char *role) {
    stdio_init_all();
    multicore_launch_core1(worker);
    uint32_t marker=0, reply=0;
    bool ready=multicore_fifo_pop_timeout_us(1000000,&marker) && marker==GIZMO_CORE_READY;
    bool sent=ready && multicore_fifo_push_timeout_us(0x12345678u,100000);
    bool passed=sent && multicore_fifo_pop_timeout_us(100000,&reply) && reply==(0x12345678u ^ GIZMO_CORE_READY);
    for (;;) {
        printf("Gizmo %s bench firmware | core exchange: %s\n",role,passed?"PASS":"FAIL");
        sleep_ms(2000);
    }
}
#endif
