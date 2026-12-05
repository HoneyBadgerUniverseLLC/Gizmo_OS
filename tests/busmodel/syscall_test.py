#!/usr/bin/env python3
"""Test the native kernel's BRK system-call dispatcher.

Loads the kernel image (so the irq_brk handler and the RIA-provided IRQ
vector are present), then replaces the reset vector with a tiny hand-assembled
65C02 test program that exercises the whole ABI v1 surface:

    sei / cld / ldx #$ff / txs
    lda #$01    ; GET_VERSION -> expect X:A = 0x0100
    brk / .byte signature
    cpx #$01
    bne fail
    cmp #$00
    bne fail
    ldx #'Z'    ; PUTCHAR -> expect 'Z' on the console
    lda #$02
    brk / .byte signature
    lda #$7F    ; unknown call -> expect A = 0xFF
    brk / .byte signature
    cmp #$FF
    bne fail
    lda #$AA
    sta $0F00   ; marker: success
    jmp self
fail:
    lda #$55
    sta $0F00   ; marker: failure
    jmp self
"""

import os
import sys

sys.path.insert(0, os.path.dirname(__file__))

from cpu6502 import Cpu
from machine import Machine

# Include a nonzero signature byte in each BRK; the following instruction
# must be executed intact after RTI. Patch branch and loop addresses explicitly.
PROGRAM_BASE = 0x1F00  # reserved scratch page below the app slot
program = bytearray.fromhex(
    "78 d8 a2 ff 9a a9 01 00 42 e0 01 d0 00 c9 00 d0 00 "
    "a2 5a a9 02 00 99 a9 7f 00 55 c9 ff d0 00 a9 aa 8d f0 1f "
    "4c 00 00 a9 55 8d f0 1f 4c 00 00"
)
fail = program.index(bytes.fromhex("a9 55 8d f0 1f"))
for offset in (11, 15, 29):
    assert program[offset] == 0xD0
    program[offset + 1] = fail - (offset + 2)
for offset in (36, 44):
    assert program[offset] == 0x4C
    address = PROGRAM_BASE + offset
    program[offset + 1:offset + 3] = address.to_bytes(2, "little")
PROGRAM = bytes(program)
MARKER = 0x1FF0  # inside the scratch page, clear of the program
MAX_STEPS = 100_000


def main():
    kernel_bin = os.path.abspath(os.path.join(
        os.path.dirname(__file__), "..", "..", "build", "kernel", "gizmo-kernel.bin"
    ))
    if not os.path.exists(kernel_bin):
        sys.exit(f"missing {kernel_bin}; run `sh kernel/build.sh` first")

    image = open(kernel_bin, "rb").read()
    machine = Machine()
    machine.load_image(image)
    machine.ria.set_reset_vector(PROGRAM_BASE)
    machine.sram[PROGRAM_BASE:PROGRAM_BASE + len(PROGRAM)] = PROGRAM

    cpu = Cpu(machine.read, machine.write)
    cpu.reset()
    assert cpu.pc == PROGRAM_BASE, f"cpu reset to 0x{cpu.pc:04X}"

    for _ in range(MAX_STEPS):
        cpu.step()
        if machine.sram[MARKER] != 0:
            break
    else:
        sys.exit("test program did not reach the marker within step limit")

    marker = machine.sram[MARKER]
    assert marker == 0xAA, (
        f"ABI surface failed (marker 0x{marker:02X}); cpu.pc=0x{cpu.pc:04X}"
    )
    assert b"Z" in machine.ria.tx, (
        f"PUTCHAR did not emit 'Z': {machine.ria.tx!r}"
    )

    print("PASS: ABI v1 surface exercised")
    print("      GET_VERSION -> X:A = 0x0100")
    print("      PUTCHAR     -> 'Z' on console")
    print("      unknown     -> A = 0xFF")
    print(f"      marker at $0F00 = 0x{marker:02X} (0xAA success)")


if __name__ == "__main__":
    main()
