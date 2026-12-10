#include "keyboard_host.h"
#include "keyboard.h"
#include <pico/stdlib.h>
#include <tusb.h>
static keyboard_queue_t queue;
static struct { uint8_t addr; keyboard_keys_t keys; } slots[CFG_TUH_HID];
static bool started;
uint32_t tusb_time_millis_api(void) { return to_ms_since_boot(get_absolute_time()); }
bool keyboard_host_init(void) {
    tuh_hid_set_default_protocol(HID_PROTOCOL_BOOT);
    tusb_rhport_init_t rh={.role=TUSB_ROLE_HOST,.speed=TUSB_SPEED_FULL};
    started=tusb_init(0,&rh);
    return started;
}
void tuh_hid_mount_cb(uint8_t addr,uint8_t idx,const uint8_t *descriptor,uint16_t len) {
    (void)descriptor; (void)len;
    if(idx>=CFG_TUH_HID || tuh_hid_interface_protocol(addr,idx)!=HID_ITF_PROTOCOL_KEYBOARD) return;
    slots[idx].addr=addr; keyboard_keys_reset(&slots[idx].keys);
}
void tuh_hid_umount_cb(uint8_t addr,uint8_t idx) {
    if(idx<CFG_TUH_HID && slots[idx].addr==addr) { slots[idx].addr=0; keyboard_keys_reset(&slots[idx].keys); }
}
void tuh_hid_report_received_cb(uint8_t addr,uint8_t idx,const uint8_t *report,uint16_t len) {
    if(idx<CFG_TUH_HID && slots[idx].addr==addr && tuh_hid_get_protocol(addr,idx)==HID_PROTOCOL_BOOT)
        keyboard_report(&slots[idx].keys,&queue,report,len);
}
void keyboard_host_task(void) {
    if(!started) return;
    tuh_task_ext(0,false);
    for(unsigned i=0;i<CFG_TUH_HID;++i) {
        uint8_t addr=slots[i].addr;
        if(addr && tuh_hid_receive_ready(addr,i)) (void)tuh_hid_receive_report(addr,i);
    }
}
bool keyboard_host_pop(uint8_t *byte) { return keyboard_pop(&queue,byte); }
bool keyboard_host_take_reboot(void) {
    bool requested=false;
    for(unsigned i=0;i<CFG_TUH_HID;i++) requested|=keyboard_take_reboot(&slots[i].keys);
    return requested;
}
