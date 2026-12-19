# SPDX-License-Identifier: GPL-3.0-only
"""Differential register/PC/stack/cycle checks against an independent reference."""
import sys
from pathlib import Path
from py65.devices.mpu65c02 import MPU
from hb_badge.bus import BadgeBus
from hb_badge.native import NativeCPU

library = Path(sys.argv[1]).resolve()
opcodes = [0x18,0x38,0xb8,0x29,0x09,0x49,0xc9,0xe0,0xc0,
           0xaa,0xa8,0x8a,0x98,0xc8,0x5a,0x7a,
           0x90,0xb0,0x30,0x10,0x50,0x70,
           0xba,0x24,0x4a,0x66,0x0a,0x05,0x69,0x65,0xe9,0xf5]
checks = 0
for opcode in opcodes:
    for a in (0,1,0x7f,0x80,0xff):
        for operand in (0,1,0x7f,0x80,0xff):
            for flags in (0,1,2,0x40,0x80,0xc3):
                for pc in (0x8000,0x80fd):
                    rom = bytearray([0xff])*32768
                    off=pc-0x8000
                    rom[off:off+2]=bytes((opcode,operand))
                    rom[0x7ffc:0x7ffe]=bytes((pc&255,pc>>8))
                    nb,rb=BadgeBus(rom),BadgeBus(rom)
                    native=NativeCPU(library,nb)
                    ref=MPU(memory=rb,pc=None)
                    for cpu in (native.state,ref):
                        cpu.a=a
                        cpu.x=operand
                        cpu.y=a ^ 0xff
                        cpu.sp=0x80
                        cpu.p=flags|0x20
                    nb[0x181]=rb[0x181]=operand
                    if opcode in (0x24,0x66,0x05,0x65):
                        nb[operand]=rb[operand]=a ^ 0xff
                    if opcode == 0xf5:
                        nb[(operand+operand)&255]=rb[(operand+operand)&255]=a ^ 0xff
                    native.step()
                    ref.step()
                    state=native.state
                    actual=(state.pc,state.a,state.x,state.y,state.sp,state.p&0xcf,state.cycles,nb.ram)
                    expected=(ref.pc,ref.a,ref.x,ref.y,ref.sp,ref.p&0xcf,ref.processorCycles,rb.ram)
                    assert actual==expected,(hex(opcode),a,operand,flags,hex(pc),actual[:7],expected[:7])
                    checks+=1
print(f"PASS: {checks} differential CPU cases across {len(opcodes)} additional opcodes")
