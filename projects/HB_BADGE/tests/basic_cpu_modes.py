# SPDX-License-Identifier: GPL-3.0-only
"""Differential checks of additional instructions, with nontrivial operands."""
import sys
from pathlib import Path
from py65.devices.mpu65c02 import MPU
from hb_badge.bus import BadgeBus
from hb_badge.native import NativeCPU

library = Path(sys.argv[1]).resolve()
# All additional memory-mode opcodes; reference is not involved in app execution.
cases = [
    (0x01, "indx"),
    (0x0d, "abs"),
    (0x11, "indy"),
    (0x12, "ind"),
    (0x15, "zpx"),
    (0x19, "absy"),
    (0x1d, "absx"),
    (0x21, "indx"),
    (0x25, "zp"),
    (0x2d, "abs"),
    (0x31, "indy"),
    (0x32, "ind"),
    (0x35, "zpx"),
    (0x39, "absy"),
    (0x3d, "absx"),
    (0x41, "indx"),
    (0x45, "zp"),
    (0x4d, "abs"),
    (0x51, "indy"),
    (0x52, "ind"),
    (0x55, "zpx"),
    (0x59, "absy"),
    (0x5d, "absx"),
    (0xc1, "indx"),
    (0xcd, "abs"),
    (0xd1, "indy"),
    (0xd2, "ind"),
    (0xd5, "zpx"),
    (0xd9, "absy"),
    (0x61, "indx"),
    (0x6d, "abs"),
    (0x71, "indy"),
    (0x72, "ind"),
    (0x75, "zpx"),
    (0x79, "absy"),
    (0x7d, "absx"),
    (0xe1, "indx"),
    (0xed, "abs"),
    (0xf1, "indy"),
    (0xf2, "ind"),
    (0xf9, "absy"),
    (0xfd, "absx"),
    (0xae, "abs"),
    (0xb6, "zpy"),
    (0xbe, "absy"),
    (0xac, "abs"),
    (0xb4, "zpx"),
    (0xbc, "absx"),
    (0x8e, "abs"),
    (0x96, "zpy"),
    (0x8c, "abs"),
    (0x94, "zpx"),
    (0xe4, "zp"),
    (0xec, "abs"),
    (0xc4, "zp"),
    (0xcc, "abs"),
    (0x2c, "abs"),
    (0x06, "zp"),
    (0x0e, "abs"),
    (0x16, "zpx"),
    (0x1e, "absx"),
    (0x26, "zp"),
    (0x2e, "abs"),
    (0x36, "zpx"),
    (0x3e, "absx"),
    (0x4e, "abs"),
    (0x56, "zpx"),
    (0x5e, "absx"),
    (0x6e, "abs"),
    (0x76, "zpx"),
    (0x7e, "absx"),
    (0xce, "abs"),
    (0xd6, "zpx"),
    (0xde, "absx"),
    (0xee, "abs"),
    (0xf6, "zpx"),
    (0xfe, "absx"),
]
checks = 0
for op, mode in cases:
    for val in (0, 1, 0x7f, 0x80, 0xff):
        for flags in (0, 1, 0xc3):
            for a in (0, 0x55, 0xff):
                for crossing in (False, True):
                    x, y = 3, 5
                    base = 0x20fe if crossing else 0x2010
                    zp = 0xfe if crossing else 0x40
                    operands = [zp]
                    pointers = {}
                    if mode == "zp":
                        addr = zp
                    elif mode == "zpx":
                        addr = (zp + x) & 255
                    elif mode == "zpy":
                        addr = (zp + y) & 255
                    elif mode in ("abs", "absx", "absy"):
                        operands = [base & 255, base >> 8]
                        addr = base + (x if mode == "absx" else y if mode == "absy" else 0)
                    else:
                        ptr = (zp + x) & 255 if mode == "indx" else zp
                        pointers = {ptr: base & 255, (ptr + 1) & 255: base >> 8}
                        addr = base + (y if mode == "indy" else 0)
                    rom = bytearray([0xff]) * 32768
                    instr = bytes([op] + operands)
                    rom[:len(instr)] = instr
                    rom[0x7ffc:0x7ffe] = b"\x00\x80"
                    nb, rb = BadgeBus(rom), BadgeBus(rom)
                    for bus in (nb, rb):
                        for ptr, byte in pointers.items():
                            bus[ptr] = byte
                        bus[addr] = val
                    cpu, ref = NativeCPU(library, nb), MPU(memory=rb, pc=None)
                    for state in (cpu.state, ref):
                        state.a, state.x, state.y, state.p, state.sp = a, x, y, flags | 0x20, 0xff
                    cpu.step()
                    ref.step()
                    state = cpu.state
                    actual = (state.pc,state.a,state.x,state.y,state.sp,state.p&0xcf,state.cycles,nb.ram)
                    # py65 1.2.0 reports 3 cycles for absolute DEC ($CE).
                    # An absolute read/modify/write takes 6 cycles on 65C02;
                    # compare all other state to the reference.
                    expected_cycles = 6 if op == 0xce else ref.processorCycles
                    expected = (ref.pc,ref.a,ref.x,ref.y,ref.sp,ref.p&0xcf,expected_cycles,rb.ram)
                    assert actual == expected, (hex(op), mode, val, flags, a, crossing, actual[:7], expected[:7])
                    checks += 1

# Independent wrap vectors. The py65 1.2.0 65C02 (zp) reference does
# not wrap the pointer high byte at $FF, so use explicit expected results.
for base, result, status in [
    (0x00, 0x43, 0x21), (0x20, 0x00, 0x23),
    (0x40, 0x43, 0x21), (0x60, 0x44, 0x20),
    (0xc0, 0x40, 0x21), (0xe0, 0x3d, 0x21)
]:
    for off, operand, addr, cycles in [
        (1, 0xfc, 0x20fe, 6),
        (17, 0xff, 0x2103, 6),
        (18, 0xff, 0x20fe, 5)
    ]:
        rom = bytearray([0xff]) * 32768
        rom[:2] = bytes([base + off, operand])
        rom[0x7ffc:0x7ffe] = bytes([0, 128])
        bus = BadgeBus(rom)
        bus[0xff], bus[0], bus[0x100] = 0xfe, 0x20, 0x31
        bus[addr] = 3
        cpu = NativeCPU(library, bus)
        cpu.state.a, cpu.state.x, cpu.state.y, cpu.state.p = 0x40, 3, 5, 0x21
        assert cpu.step() == cycles
        assert (cpu.state.a, cpu.state.p, cpu.state.pc) == (result, status, 0x8002), (hex(base + off), cpu.state.a, cpu.state.p)
# Explicit 65C02 indirect-JMP page crossing and accumulator ROL.
rom = bytearray([0xff]) * 32768
rom[:4] = bytes([0x6c, 0xff, 0x20, 0x2a])
rom[0x7ffc:0x7ffe] = b"\x00\x80"
bus = BadgeBus(rom)
bus[0x20ff], bus[0x2100], bus[0x2000] = 3, 0x80, 0x42
cpu = NativeCPU(library, bus)
assert cpu.step() == 6 and cpu.state.pc == 0x8003
cpu.state.a, cpu.state.p = 0x80, 0x21
assert cpu.step() == 2 and cpu.state.a == 1 and cpu.state.p == 0x21
print(f"PASS: {checks} differential CPU addressing cases plus 18 pointer-wrap and JMP/ROL vectors")
