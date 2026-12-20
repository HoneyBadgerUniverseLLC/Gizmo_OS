# SPDX-License-Identifier: GPL-3.0-only
"""Independent arithmetic oracle for valid packed BCD and documented flags."""
import sys
from pathlib import Path
from hb_badge.bus import BadgeBus
from hb_badge.native import NativeCPU
lib=Path(sys.argv[1]).resolve()

def bcd(i): return ((i//10)<<4)|(i%10)

count=0
for opcode in (0x69,0xe9):
    for right in range(100):
        rom=bytearray([0xff])*32768
        rom[:2]=bytes([opcode,bcd(right)])
        rom[0x7ffc:0x7ffe]=b"\x00\x80"
        bus=BadgeBus(rom)
        cpu=NativeCPU(lib,bus)
        for left in range(100):
            for carry in (0,1):
                cpu.state.pc=0x8000
                cpu.state.a=bcd(left)
                cpu.state.p=0x28|carry
                before=cpu.state.cycles
                assert cpu.step()==3 and cpu.state.cycles-before==3
                raw=left+right+carry if opcode==0x69 else left-right-(1-carry)
                val=bcd(raw%100)
                expected_c=raw>=100 if opcode==0x69 else raw>=0
                p=cpu.state.p
                assert cpu.state.a==val
                assert bool(p&1)==expected_c
                assert bool(p&2)==(val==0)
                assert bool(p&128)==bool(val&128)
                assert p&8 and not p&4
                count+=1
print(f"PASS: {count} exhaustive valid BCD ADC/SBC operand/carry cases")
# Known ADC overflow boundary: 79 + 00 + 1 = 80, decimal C clear, N,V set.
rom=bytearray([0xff])*32768; rom[:2]=b"\x69\x00"; rom[0x7ffc:0x7ffe]=b"\x00\x80"
cpu=NativeCPU(lib,BadgeBus(rom)); cpu.state.a=0x79; cpu.state.p=0x29
cpu.step()
assert (cpu.state.a,cpu.state.p&0xc3)==(0x80,0xc0)
print("PASS: decimal ADC overflow boundary")
