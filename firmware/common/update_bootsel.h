#ifndef GIZMO_UPDATE_BOOTSEL_H
#define GIZMO_UPDATE_BOOTSEL_H
#include <stdbool.h>
#include <stdint.h>
/* Explicit two-stage request. Time arithmetic is wrap-safe. */
typedef struct { uint32_t deadline; unsigned state; } update_bootsel_t;
enum { UPDATE_IDLE, UPDATE_ARMED, UPDATE_PENDING };
void update_expire(update_bootsel_t *s,uint32_t now);
bool update_arm(update_bootsel_t *s,uint32_t now,bool safe);
bool update_confirm(update_bootsel_t *s,uint32_t now,bool safe);
void update_cancel(update_bootsel_t *s);
bool update_due(update_bootsel_t *s,uint32_t now);
#endif
