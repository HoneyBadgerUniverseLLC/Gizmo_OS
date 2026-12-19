# SPDX-License-Identifier: GPL-3.0-only
"""Known-result tests for indexed and indirect memory addressing."""
import sys
from pathlib import Path
from hb_badge.bus import BadgeBus
from hb_badge.native import NativeCPU

library = Path(sys.argv[1]).resolve()
# op, instruction operands, X, Y, pointer initialization, destination, cycles.
cases = [
    (0xb5,[0xff],2,0,{},1,4),
    (0xb9,[0xff,0x20],0,2,{},0x2101,5),
    (0xb9,[0x10,0x20],0,2,{},0x2012,4),
    (0xb9,[0xff,0xff],0,2,{},1,5),
    (0xa1,[0xfe],1,0,{0xff:0x34,0:0x12},0x1234,6),
    (0xa1,[0xff],2,0,{1:0x34,2:0x12},0x1234,6),
    (0xb1,[0xff],0,2,{0xff:0xff,0:0x20},0x2101,6),
    (0xb1,[0xff],0,2,{0xff:0x11,0:0x20},0x2013,5),
    (0xb2,[0xff],7,9,{0xff:0x34,0:0x12},0x1234,5),
    (0x95,[0xff],2,0,{},1,4),
    (0x9d,[0xff,0x20],2,0,{},0x2101,5),
    (0x99,[0xff,0x20],0,2,{},0x2101,5),
    (0x81,[0xfe],1,0,{0xff:0x34,0:0x12},0x1234,6),
    (0x91,[0xff],0,2,{0xff:0xff,0:0x20},0x2101,6),
    (0x92,[0xff],7,9,{0xff:0x34,0:0x12},0x1234,5),
    (0x74,[0xff],2,0,{},1,4),
    (0x9c,[0x34,0x12],7,9,{},0x1234,4),
    (0x9e,[0xff,0x20],2,0,{},0x2101,5),
    (0x9d,[0xff,0xff],2,0,{},1,5),
]
loads={0xb5,0xb9,0xa1,0xb1,0xb2}
zeros={0x74,0x9c,0x9e}
count=0
for op, operands, x, y, pointers, address, cycles in cases:
    for value in (0,1,0x80,0xff):
        rom=bytearray([0xff])*32768
        instr=bytes([op]+operands)
        rom[:len(instr)]=instr
        rom[0x7ffc:0x7ffe]=b"\x00\x80"
        bus=BadgeBus(rom)
        bus[address]=value
        for ptr,b in pointers.items(): bus[ptr]=b
        cpu=NativeCPU(library,bus)
        cpu.state.a=0x52; cpu.state.x=x; cpu.state.y=y; cpu.state.p=0x65
        before=bytearray(bus.ram)
        assert cpu.step()==cycles,hex(op)
        assert cpu.state.pc==0x8000+len(instr)
        assert (cpu.state.x,cpu.state.y,cpu.state.sp)==(x,y,0xff)
        if op in loads:
            assert cpu.state.a==value
            assert cpu.state.p==(0x65|(value&128)|(2 if not value else 0))
        else:
            before[address]=0 if op in zeros else 0x52
            assert cpu.state.a==0x52 and cpu.state.p==0x65
        assert before==bus.ram,(hex(op),hex(address))
        count+=1
print(f"PASS: {count} explicit indexed/wrap/page-crossing CPU cases")
