#ifndef MOCK_FLASH_H
#define MOCK_FLASH_H
#include <stddef.h>
#include <stdint.h>
#define FLASH_SECTOR_SIZE 4096u
#define FLASH_PAGE_SIZE 256u
#define PICO_FLASH_SIZE_BYTES (4*1024*1024)
void flash_range_erase(uint32_t,size_t);
void flash_range_program(uint32_t,const uint8_t *,size_t);
#endif
