#!/usr/bin/env python3
"""Boot the native kernel through the RIA memory-load bootstrap loop.

The physical RIA cannot address SRAM directly (it only presents the 32-byte
register window), so it programs a self-modifying copy loop into its window
at $FFF0 and releases reset. The 65C02 runs the loop, copying the kernel
image byte by byte; the RIA patches the operands as the loop advances. This
test models that entire boot chain — loop machine code, operand patching,
reset-vector swap and verify — before any firmware runs on hardware.

Loop ($FFF0):
    A9 xx      LDA #byte
    8D lo hi   STA addr
    80 F9      BRA $FFF0
"""

import os
import sys

sys.path.insert(0, os.path.dirname(__file__))

from cpu6502 import Cpu
from machine import Machine

BANNER = b"GizmoOS native kernel\r\n"
LOOP = bytes([0xA9, 0x00, 0x8D, 0x00, 0x00, 0x80, 0xF9])
LOOP_BASE = 0xFFF0
IMAGE_BASE = 0x0200
MAX_STEPS = 100_000


def main():
    kernel_bin = os.path.abspath(os.path.join(
        os.path.dirname(__file__), "..", "..", "build", "kernel", "gizmo-kernel.bin"
    ))
    if not os.path.exists(kernel_bin):
        sys.exit(f"missing {kernel_bin}; run `sh kernel/build.sh` first")

    image = open(kernel_bin, "rb").read()
    assert len(image) == 0x10000 - 0x0200, len(image)

    machine = Machine()

    # Program the bootstrap loop into the RIA register window and point reset
    # at it, exactly as the firmware does before releasing reset.
    for i, byte in enumerate(LOOP):
        machine.ria.regs[(LOOP_BASE - 0xFFE0) + i] = byte
    machine.ria.set_reset_vector(LOOP_BASE)

    cpu = Cpu(machine.read, machine.write)
    cpu.reset()
    assert cpu.pc == LOOP_BASE, f"cpu reset to 0x{cpu.pc:04X}, expected 0xFFF0"

    # The loop copies the SRAM region $0200-$FEFF only; the vectors at
    # $FFFA-$FFFF are outside the bus-addressable SRAM and are written
    # directly into the RIA window by the firmware (the real ria_write_buf
    # does the same). $FF00-$FFF9 is reserved and skipped.
    sram_len = 0xFF00 - IMAGE_BASE  # $0200..$FEFF inclusive

    for offset in range(sram_len):
        addr = IMAGE_BASE + offset
        byte = image[offset]
        machine.ria.regs[0x11] = byte        # $FFF1: LDA immediate
        machine.ria.regs[0x13] = addr & 0xFF # $FFF3: STA address low
        machine.ria.regs[0x14] = addr >> 8   # $FFF4: STA address high
        cpu.step()  # LDA #byte
        cpu.step()  # STA addr -> SRAM[addr] = byte
        cpu.step()  # BRA back to $FFF0
        assert machine.sram[addr] == byte, (
            f"byte {offset:04X} at ${addr:04X}: "
            f"got {machine.sram[addr]:02X}, want {byte:02X}"
        )
    assert cpu.pc == LOOP_BASE

    # Write the NMI/RESET/IRQ vectors directly into the RIA window.
    vec_off = 0xFFFA - IMAGE_BASE
    for i in range(6):
        machine.ria.regs[0x1A + i] = image[vec_off + i]

    # Verify the SRAM image, then swap the reset vector to the kernel entry
    # and boot it.
    for offset, byte in enumerate(image[:sram_len]):
        addr = IMAGE_BASE + offset
        assert machine.sram[addr] == byte, f"verify failed at ${addr:04X}"

    machine.ria.set_reset_vector(0x0200)
    cpu.reset()
    assert cpu.pc == 0x0200

    for _ in range(MAX_STEPS):
        cpu.step()
        if machine.ria.tx.endswith(BANNER):
            break
    else:
        sys.exit("kernel did not emit banner after action-loop load")

    assert machine.ria.tx == BANNER
    print("PASS: kernel loaded via $FFF0 bootstrap loop and booted")
    print(f"      loaded {sram_len} bytes at ${IMAGE_BASE:04X} through the loop")
    print(f"      banner: {machine.ria.tx!r}")


if __name__ == "__main__":
    main()
