#ifndef GIZMO_KEYBOARD_HOST_H
#define GIZMO_KEYBOARD_HOST_H
#include <stdbool.h>
#include <stdint.h>
bool keyboard_host_init(void);
void keyboard_host_task(void);
bool keyboard_host_pop(uint8_t *byte);
#endif
