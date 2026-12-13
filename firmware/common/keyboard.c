/* USB HID boot-keyboard reports to the native console's ASCII input. */
#include "keyboard.h"
#include <string.h>
void keyboard_keys_reset(keyboard_keys_t *keys) { memset(keys,0,sizeof *keys); }
bool keyboard_take_reboot(keyboard_keys_t *keys) {
    bool requested=keys->reboot;
    keys->reboot=false;
    return requested;
}
static bool contains(const uint8_t *p, uint8_t key) {
    for(unsigned i=0;i<6;++i) if(p[i]==key) return true;
    return false;
}
static void push(keyboard_queue_t *q,uint8_t c) {
    if(!c) return;
    if(q->count==KEYBOARD_FIFO) { ++q->dropped; return; }
    q->data[(q->head+q->count)%KEYBOARD_FIFO]=c; ++q->count;
}
bool keyboard_pop(keyboard_queue_t *q,uint8_t *byte) {
    if(!q->count) return false;
    *byte=q->data[q->head]; q->head=(q->head+1)%KEYBOARD_FIFO; --q->count; return true;
}
static uint8_t translate(uint8_t key,uint8_t modifiers,bool caps) {
    bool shift=(modifiers&0x22)!=0, ctrl=(modifiers&0x11)!=0;
    if(modifiers&0xcc) return 0; /* Alt and GUI combinations are not text. */
    if(ctrl) return key==6 ? 3 : key==22 ? 19 : 0; /* Ctrl-C, Ctrl-S */
    if(key>=4 && key<=29) return (uint8_t)((shift!=caps?'A':'a')+key-4);
    if(key>=30 && key<=39) return (uint8_t)(shift?"!@#$%^&*()"[key-30]:"1234567890"[key-30]);
    switch(key) {
    case 40: case 88:return '\r';
    case 41:return 27; /* Escape */
    case 42:return 8;
    case 44:return ' ';
    case 45:return shift?'_':'-';
    case 46:return shift?'+':'=';
    case 47:return shift?'{':'[';
    case 48:return shift?'}':']';
    case 49:return shift?'|':92;
    case 51:return shift?':':';';
    case 52:return shift?'"':39;
    case 53:return shift?'~':'`';
    case 54:return shift?'<':',';
    case 55:return shift?'>':'.';
    case 56:return shift?'?':'/';
    case 76:return 127;
    default:return 0;
    }
}
void keyboard_report(keyboard_keys_t *keys,keyboard_queue_t *queue,const uint8_t *report,size_t len) {
    if(len!=8 || report[1]!=0) return;
    const uint8_t *current=report+2;
    for(unsigned i=0;i<6;++i) if(current[i]>=1 && current[i]<=3) return; /* rollover/error: retain old state */
    if(contains(current,57) && !contains(keys->previous,57)) keys->caps=!keys->caps;
    /* Ctrl+Alt+Del is a reboot chord, never text. HID modifiers: Ctrl is
     * bit0/bit4, Alt is bit2/bit6; Delete is usage 76. Latch on the press
     * edge so holding the chord cannot reboot repeatedly. */
    if((report[0]&0x11) && (report[0]&0x44) &&
       contains(current,76) && !contains(keys->previous,76))
        keys->reboot=true;
    for(unsigned i=0;i<6;++i) {
        uint8_t k=current[i]; bool duplicate=false;
        for(unsigned j=0;j<i;++j) if(current[j]==k) duplicate=true;
        if(k && !duplicate && !contains(keys->previous,k)) push(queue,translate(k,report[0],keys->caps));
    }
    memcpy(keys->previous,current,6);
}
