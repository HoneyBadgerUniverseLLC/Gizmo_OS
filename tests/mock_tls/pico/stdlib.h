#ifndef MOCK_TLS_PICO_STDLIB_H
#define MOCK_TLS_PICO_STDLIB_H
#include <stdint.h>
#include <time.h>
static inline uint64_t time_us_64(void) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint64_t)t.tv_sec*1000000u+(uint64_t)t.tv_nsec/1000u;
}
#endif
