#include <stdint.h>
extern uint8_t fake_flash[12288];
#define XIP_BASE ((uintptr_t)fake_flash-(4*1024*1024-12288))
