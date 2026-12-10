#include "update_bootsel.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    update_bootsel_t s={0};
    assert(!update_confirm(&s,0,true));
    assert(!update_arm(&s,0,false));
    assert(update_arm(&s,10,true));
    assert(!update_arm(&s,20,true));
    assert(!update_confirm(&s,20,false));
    assert(!update_confirm(&s,30010,true));
    assert(update_arm(&s,30011,true));
    assert(update_confirm(&s,30012,true));
    assert(!update_due(&s,45011));
    update_cancel(&s);
    assert(!update_due(&s,45012));
    assert(update_arm(&s,0xfffffff0u,true));
    assert(update_confirm(&s,0xfffffff1u,true));
    assert(!update_due(&s,0x3a88u));
    assert(update_due(&s,0x3a89u));
    assert(!update_due(&s,0x3a89u));
    puts("PASS software BOOTSEL arm, confirm, cancellation, timeout and clock wrap");
}
