/* Host test for the memory-load action loop state machine. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "../firmware/common/action.h"
#include "../firmware/common/memload.h"

int main(void)
{
    uint8_t image[8] = {0x78, 0xD8, 0xA2, 0xFF, 0x9A, 0x4C, 0x00, 0x02};
    uint8_t loop[7];
    uint8_t byte_off, addr_off;
    memload_encode(loop, &byte_off, &addr_off);

    action_load_t a;
    action_load_init(&a, image, sizeof image, 0x0200);

    /* The first patch writes image[0] and address 0x0200. */
    assert(action_load_patch(&a, loop, byte_off, addr_off));
    assert(loop[1] == 0x78);
    assert(loop[3] == 0x00);
    assert(loop[4] == 0x02);

    /* Advance through the rest and confirm each address increments. */
    for (size_t i = 1; i < sizeof image; i++)
    {
        assert(action_load_patch(&a, loop, byte_off, addr_off));
        assert(loop[1] == image[i]);
        uint16_t addr = (uint16_t)(0x0200 + i);
        assert(loop[3] == (addr & 0xFF));
        assert(loop[4] == (addr >> 8));
    }

    /* Complete: no more bytes. */
    uint8_t byte;
    uint16_t addr;
    assert(!action_load_next(&a, &byte, &addr));
    assert(!action_load_patch(&a, loop, byte_off, addr_off));

    puts("Action load state machine tests passed");
    return 0;
}
