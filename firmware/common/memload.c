/* GizmoOS RIA memory-load bootstrap loop encoder. See memload.h. */
#include "memload.h"

void memload_encode(uint8_t loop[MEMLOAD_LEN], uint8_t *byte_off, uint8_t *addr_off)
{
    loop[0] = 0xA9; /* LDA #imm */
    loop[1] = 0x00; /* operand (patched) */
    loop[2] = 0x8D; /* STA abs */
    loop[3] = 0x00; /* address low (patched) */
    loop[4] = 0x00; /* address high (patched) */
    loop[5] = 0x80; /* BRA */
    loop[6] = 0xF9; /* -7, back to $FFF0 */
    *byte_off = 1;
    *addr_off = 3;
}

void memload_patch(uint8_t loop[MEMLOAD_LEN], uint8_t value, uint16_t addr,
                   uint8_t byte_off, uint8_t addr_off)
{
    loop[byte_off] = value;
    loop[addr_off] = addr & 0xFF;
    loop[addr_off + 1] = (uint8_t)(addr >> 8);
}
