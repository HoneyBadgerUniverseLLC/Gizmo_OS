/* GizmoOS RIA memory-load action loop state machine. See action.h. */
#include "action.h"

#include "memload.h"

void action_load_init(action_load_t *a, const uint8_t *image, size_t len,
                      uint16_t base)
{
    a->image = image;
    a->len = len;
    a->pos = 0;
    a->base = base;
    a->final_store_pending = false;
}

bool action_load_next(action_load_t *a, uint8_t *byte, uint16_t *addr)
{
    if (a->pos >= a->len)
        return false;
    *byte = a->image[a->pos];
    *addr = (uint16_t)(a->base + a->pos);
    a->pos++;
    return true;
}

bool action_load_patch(action_load_t *a, uint8_t loop[7],
                       uint8_t byte_off, uint8_t addr_off)
{
    uint8_t byte;
    uint16_t addr;
    if (!action_load_next(a, &byte, &addr))
        return false;
    memload_patch(loop, byte, addr, byte_off, addr_off);
    return true;
}

action_event_t action_load_read(action_load_t *a, uint8_t reg,
                                uint8_t loop[7], uint8_t byte_off,
                                uint8_t addr_off)
{
    if (reg == 0x15 && a->final_store_pending)
        return ACTION_COMPLETE;
    if (reg != 0x14 || a->final_store_pending)
        return ACTION_NO_CHANGE;
    if (action_load_patch(a, loop, byte_off, addr_off))
        return ACTION_PATCHED;
    a->final_store_pending = true;
    return ACTION_NO_CHANGE;
}
