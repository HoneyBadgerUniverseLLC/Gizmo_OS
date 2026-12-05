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

static void verify_address(action_verify_t *v, uint8_t loop[ACTION_VERIFY_LEN])
{
    uint16_t addr = (uint16_t)(v->base + v->pos);
    loop[1] = (uint8_t)addr;
    loop[2] = (uint8_t)(addr >> 8);
}

void action_verify_init(action_verify_t *v, const uint8_t *image, size_t len,
                        uint16_t base, uint8_t loop[ACTION_VERIFY_LEN])
{
    *v = (action_verify_t){ .image = image, .len = len, .base = base };
    loop[0] = 0xAD; /* LDA abs */
    loop[3] = 0x8D; /* STA $FFE3 */
    loop[4] = 0xE3;
    loop[5] = 0xFF;
    loop[6] = 0x80; /* BRA -8 */
    loop[7] = 0xF8;
    verify_address(v, loop);
}

action_verify_result_t action_verify_byte(action_verify_t *v, uint8_t value,
                                          uint8_t loop[ACTION_VERIFY_LEN])
{
    if (v->failed || v->pos >= v->len || value != v->image[v->pos])
    {
        v->failed = true;
        return VERIFY_MISMATCH;
    }
    if (++v->pos == v->len)
        return VERIFY_COMPLETE;
    verify_address(v, loop);
    return VERIFY_NEXT;
}
