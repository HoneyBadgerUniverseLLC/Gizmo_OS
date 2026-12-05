#ifndef GIZMO_KEYBOARD_H
#define GIZMO_KEYBOARD_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#define KEYBOARD_FIFO 64u
typedef struct { uint8_t previous[6]; bool caps; } keyboard_keys_t;
typedef struct { uint8_t data[KEYBOARD_FIFO]; unsigned head, count, dropped; } keyboard_queue_t;
void keyboard_keys_reset(keyboard_keys_t *keys);
void keyboard_report(keyboard_keys_t *keys, keyboard_queue_t *queue, const uint8_t *report, size_t len);
bool keyboard_pop(keyboard_queue_t *queue, uint8_t *byte);
#endif
