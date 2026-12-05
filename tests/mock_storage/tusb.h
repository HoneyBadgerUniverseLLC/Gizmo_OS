#ifndef MOCK_TUSB_H
#define MOCK_TUSB_H
#include <stdbool.h>
#include <stdint.h>
#define MSC_CSW_STATUS_PASSED 0
typedef struct { uint8_t status; uint32_t data_residue; } mock_csw_t;
typedef struct { const mock_csw_t *csw; uintptr_t user_arg; } tuh_msc_complete_data_t;
typedef bool (*tuh_msc_complete_cb_t)(uint8_t, const tuh_msc_complete_data_t *);
uint32_t tuh_msc_get_block_size(uint8_t, uint8_t);
uint32_t tuh_msc_get_block_count(uint8_t, uint8_t);
bool tuh_msc_ready(uint8_t);
bool tuh_msc_read10(uint8_t, uint8_t, void *, uint32_t, uint16_t, tuh_msc_complete_cb_t, uintptr_t);
bool tuh_msc_write10(uint8_t, uint8_t, void *, uint32_t, uint16_t, tuh_msc_complete_cb_t, uintptr_t);
void tuh_task_ext(uint32_t, bool);
void tuh_msc_mount_cb(uint8_t);
void tuh_msc_umount_cb(uint8_t);
#endif
