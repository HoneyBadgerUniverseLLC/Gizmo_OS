/* Host test for the memory-load bootstrap loop encoder. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "../firmware/common/memload.h"

int main(void)
{
    uint8_t loop[MEMLOAD_LEN];
    uint8_t byte_off, addr_off;
    memload_encode(loop, &byte_off, &addr_off);

    /* The machine code must be exactly LDA #imm, STA abs, BRA -7. */
    uint8_t expect[MEMLOAD_LEN] = {0xA9, 0x00, 0x8D, 0x00, 0x00, 0x80, 0xF9};
    for (int i = 0; i < MEMLOAD_LEN; i++)
        assert(loop[i] == expect[i]);
    assert(byte_off == 1);
    assert(addr_off == 3);

    /* Patching writes the immediate byte and the 16-bit store address. */
    memload_patch(loop, 0x5A, 0x1234, byte_off, addr_off);
    assert(loop[1] == 0x5A);
    assert(loop[3] == 0x34);
    assert(loop[4] == 0x12);

    /* The patched loop is still a valid copy of 0x5A into $1234. */
    memload_patch(loop, 0xA5, 0xFFFC, byte_off, addr_off);
    assert(loop[1] == 0xA5);
    assert(loop[3] == 0xFC);
    assert(loop[4] == 0xFF);

    puts("Memory-load loop encoder tests passed");
    return 0;
}
