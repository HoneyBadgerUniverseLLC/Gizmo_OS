#include "update_bootsel.h"
static bool reached(uint32_t now,uint32_t deadline) {
    return (uint32_t)(now-deadline)<0x80000000u;
}
void update_expire(update_bootsel_t *s,uint32_t now) {
    if(s->state==UPDATE_ARMED && reached(now,s->deadline))s->state=UPDATE_IDLE;
}
bool update_arm(update_bootsel_t *s,uint32_t now,bool safe) {
    update_expire(s,now);
    if(!safe || s->state!=UPDATE_IDLE)return false;
    s->state=UPDATE_ARMED;s->deadline=now+30000u;return true;
}
bool update_confirm(update_bootsel_t *s,uint32_t now,bool safe) {
    update_expire(s,now);
    if(!safe || s->state!=UPDATE_ARMED)return false;
    s->state=UPDATE_PENDING;s->deadline=now+15000u;return true;
}
void update_cancel(update_bootsel_t *s) {s->state=UPDATE_IDLE;}
bool update_due(update_bootsel_t *s,uint32_t now) {
    update_expire(s,now);
    if(s->state!=UPDATE_PENDING || !reached(now,s->deadline))return false;
    update_cancel(s);return true;
}
