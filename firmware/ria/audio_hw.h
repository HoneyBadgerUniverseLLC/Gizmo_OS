#ifndef GIZMO_AUDIO_HW_H
#define GIZMO_AUDIO_HW_H
#include <stdint.h>
enum { AUDIO_CAPS_CMD=0x50,AUDIO_NOTE_CMD,AUDIO_MUTE_CMD,AUDIO_MASTER_CMD,AUDIO_STATUS_CMD };
uint8_t audio_hw_service(uint8_t *ram,uint8_t cmd);
void audio_hw_mute(void);
#endif
