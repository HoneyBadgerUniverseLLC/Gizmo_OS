#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../firmware/common/keyboard.h"
#include "../firmware/common/ria_core.h"
#include "../firmware/common/ria_console.h"
static keyboard_keys_t k;
static keyboard_queue_t q;
static uint8_t xram[RIA_XRAM_SIZE];
static void report(uint8_t mod,uint8_t a,uint8_t b) {
    uint8_t r[8]={mod,0,a,b,0,0,0,0};keyboard_report(&k,&q,r,8);
}
static void key(uint8_t mod,uint8_t code) { report(0,0,0);report(mod,code,0); }
static void expect(uint8_t want) {uint8_t c=0;assert(keyboard_pop(&q,&c)&&c==want);}
static void empty(void) { uint8_t c;assert(!keyboard_pop(&q,&c)); }
static bool receive(void *ctx,uint8_t *byte) { return keyboard_pop(ctx,byte); }
static void discard(void *ctx,uint8_t byte) { (void)ctx;(void)byte; }
int main(void) {
    keyboard_keys_reset(&k);
    report(0,4,0);expect('a');report(0,4,0);empty();report(0,1,0);report(0,4,0);empty();
    key(2,4);expect('A');key(0x20,30);expect('!');key(0,57);empty();key(0,4);expect('A');key(2,4);expect('a');key(0,57);empty();
    key(0,40);expect(13);key(0,41);expect(27);report(0,41,0);empty();key(0,41);expect(27);key(0,42);expect(8);key(0,76);expect(127);key(0x10,6);expect(3);key(1,22);expect(19);key(1,4);empty();key(8,4);empty();key(4,4);empty();
    report(0,0,0);report(0,4,4);expect('a');empty();report(0,4,5);expect('b');empty();
    { uint8_t bad[8]={0,1,6,0,0,0,0,0};keyboard_report(&k,&q,bad,8);keyboard_report(&k,&q,bad,7);empty(); }
    keyboard_keys_reset(&k);report(0,4,0);expect('a');empty();
    for(unsigned i=0;i<KEYBOARD_FIFO+3;++i)key(0,4+(i%2));
    assert(q.count==KEYBOARD_FIFO&&q.dropped==3);
    for(unsigned i=0;i<KEYBOARD_FIFO;++i) {
        expect(i%2?'b':'a');
    }
    empty();
    ria_core_t core;ria_core_init(&core,xram);ria_console_t console;ria_console_init(&console,discard,receive,&q);
    for(unsigned i=0;i<40;++i)key(0,4+i%2);
    assert(ria_console_task(&core,&console));assert(core.rx_count==RIA_RX_FIFO&&q.count==8);
    for(unsigned i=0;i<RIA_RX_FIFO;++i)assert(ria_core_reg_read(&core,2)==(i%2?'b':'a'));
    assert(ria_console_task(&core,&console));assert(core.rx_count==8&&q.count==0);
    for(unsigned i=0;i<8;++i)assert(ria_core_reg_read(&core,2)==(i%2?'b':'a'));
    /* Ctrl+Alt+Del reboots once per press and never emits text. */
    keyboard_keys_reset(&k);
    assert(!keyboard_take_reboot(&k));
    { uint8_t del[8]={0x05,0,76,0,0,0,0,0}; /* left Ctrl + left Alt + Del */
      keyboard_report(&k,&q,del,8); empty(); }
    assert(keyboard_take_reboot(&k) && !keyboard_take_reboot(&k));
    { uint8_t hold[8]={0x05,0,76,0,0,0,0,0}; keyboard_report(&k,&q,hold,8); }
    assert(!keyboard_take_reboot(&k)); /* still held: no repeat */
    { uint8_t rel[8]={0x05,0,0,0,0,0,0,0}; keyboard_report(&k,&q,rel,8); empty(); }
    { uint8_t again[8]={0x05,0,76,0,0,0,0,0}; keyboard_report(&k,&q,again,8); }
    assert(keyboard_take_reboot(&k));
    /* Del alone, Ctrl+Del and Alt+Del are ordinary input, not reboots. */
    keyboard_keys_reset(&k);
    { uint8_t d[8]={0,0,76,0,0,0,0,0}; keyboard_report(&k,&q,d,8); }
    { uint8_t c[8]={0x01,0,76,0,0,0,0,0}; keyboard_report(&k,&q,c,8); }
    { uint8_t a[8]={0x04,0,76,0,0,0,0,0}; keyboard_report(&k,&q,a,8); }
    assert(!keyboard_take_reboot(&k));
    puts("PASS: Ctrl+Alt+Del latches one reboot per press and stays out of the text queue");
    puts("PASS: boot HID key translation, modifiers, Ctrl-C, release/rollover, duplicates, queue bounds and RIA FIFO backpressure");
    return 0;
}
