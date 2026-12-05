#include <stdint.h>
extern uint8_t fake_flash[8192];
#define XIP_BASE ((uintptr_t)fake_flash-(4*1024*1024-8192))
