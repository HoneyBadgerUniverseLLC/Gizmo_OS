# SPDX-License-Identifier: GPL-3.0-only
"""Independent known-answer W65C02S tests for opcode completion; no py65."""
import sys
from pathlib import Path
from hb_badge.native import NativeCPU

LIB = Path(sys.argv[1]).resolve()
C,Z,I,D,B,U,V,N = 1,2,4,8,16,32,64,128

class RAM:
    def __init__(self):
        self.mem=bytearray(65536)
        self.irq=False
        self.mem[0xfffa:]=bytes([0,0x90,0,0x80,0,0x91])
    def advance_rx(self, _cycle): pass
    def __getitem__(self, addr): return self.mem[addr]
    def __setitem__(self, addr, value): self.mem[addr]=value

def fixture(code, pc=0x8000, a=0, x=0, p=U):
    bus=RAM()
    bus.mem[pc:pc+len(code)]=bytes(code)
    cpu=NativeCPU(LIB,bus)
    s=cpu.state
    s.pc,s.a,s.x,s.p=pc,a,x,p
    return cpu,bus,s

def step(cpu,cost):
    before=cpu.state.cycles
    assert cpu.step()==cost
    assert cpu.state.cycles==before+cost

# Smoke every byte value with D clear, including every documented operation
# and reserved NOP. Separate known-answer fixtures below check new semantics.
for opcode in range(256):
    cpu,bus,s=fixture([opcode,0x10,0])
    assert cpu.step()>0,hex(opcode)
print("PASS: every one of 256 opcode values executes in native C")

# Explicit WDC reserved NOP length/cycle table (44 encodings).
reserved = {op:(2,2) for op in (0x02,0x22,0x42,0x62,0x82,0xc2,0xe2)}
reserved.update({op:(1,1) for op in range(0x03,256,16)})
reserved.update({op:(1,1) for op in (0x0b,0x1b,0x2b,0x3b,0x4b,0x5b,0x6b,0x7b,0x8b,0x9b,0xab,0xbb,0xeb,0xfb)})
reserved.update({0x44:(2,3),0x54:(2,4),0xd4:(2,4),0xf4:(2,4),0x5c:(3,8),0xdc:(3,4),0xfc:(3,4)})
assert len(reserved)==44
for op,(length,cost) in reserved.items():
    for p in (U,U|C|D|V|N|I|Z):
        cpu,bus,s=fixture([op,0xaa,0xbb],a=0x12,x=0x34,p=p)
        original=bytes(bus.mem)
        step(cpu,cost)
        assert (s.pc,s.a,s.x,s.sp,s.p)==(0x8000+length,0x12,0x34,0xff,p),hex(op)
        assert bytes(bus.mem)==original
print("PASS: 88 reserved NOP length, timing and unchanged-state cases")

# BIT immediate must preserve N/V, BIT memory must copy them from memory.
for a in (0,1,0xff):
    for v in (0,1,0x40,0x80,0xc1):
        for flags in (U|C,U|N|V|C):
            c,b,s=fixture([0x89,v],a=a,p=flags)
            step(c,2)
            assert s.p==(flags|Z if (a&v)==0 else flags&~Z)
            for op,operands,addr,x,cost in ((0x34,[0xff],0x01,2,4),
                                           (0x3c,[0x10,0x20],0x2012,2,4),
                                           (0x3c,[0xff,0x20],0x2101,2,5)):
                c,b,s=fixture([op]+operands,a=a,x=x,p=flags)
                b[addr]=v
                step(c,cost)
                assert s.p==(flags&~(N|V|Z))|(v&(N|V))|(Z if not a&v else 0)
                assert s.a==a and b[addr]==v
# TRB/TSB affect Z from the original memory, preserve all other flags.
for op,operand,addr,cost in ((0x04,[0x10],0x10,5),(0x0c,[0x34,0x12],0x1234,6),
                             (0x14,[0x10],0x10,5),(0x1c,[0x34,0x12],0x1234,6)):
    for a in (0,1,0x55,0xff):
        for v in (0,1,0xaa,0xff):
            flags=U|C|N|V|D|I|Z
            c,b,s=fixture([op]+operand,a=a,p=flags)
            b[addr]=v
            step(c,cost)
            assert b[addr]==(v&~a if op&0x10 else v|a)
            assert s.p==(flags&~Z)|(Z if not a&v else 0)
# Accumulator forms are one byte, no RAM writes.
for op,delta in ((0x1a,1),(0x3a,-1)):
    for a in range(256):
        c,b,s=fixture([op,0xff],a=a,p=U|C|V)
        before=bytes(b.mem)
        step(c,2)
        value=(a+delta)&255
        assert (s.a,s.pc,s.p)==(value,0x8001,U|C|V|(value&N)|(Z if value==0 else 0))
        assert bytes(b.mem)==before
# Indexed indirect JMP uses full 16-bit pointer, including page and address wrap.
for base,x,ptr in ((0x2000,2,0x2002),(0x20ff,1,0x2100),(0xfffe,1,0xffff),(0xffff,2,1)):
    c,b,s=fixture([0x7c,base&255,base>>8],x=x)
    b[ptr]=0x34
    b[(ptr+1)&65535]=0x12
    step(c,6)
    assert s.pc==0x1234
print("PASS: 120 BIT, 64 TSB/TRB, 512 INC/DEC accumulator and 4 JMP indexed-indirect cases")

# All bit positions, both original bit values, all flag states preserved.
for high in (0,0x80):
    for bit in range(8):
        for value in (0,0xff,0x55,0xaa):
            c,b,s=fixture([high|(bit<<4)|7,0x12],p=U|N|V|D|I|C|Z)
            b[0x12]=value
            flags=s.p
            step(c,5)
            result=value|(1<<bit) if high else value&~(1<<bit)
            assert (b[0x12],s.pc,s.p)==(result,0x8002,flags)
            for pc,offset in ((0x8000,4),(0x80fc,4),(0x8100,-8)):
                c,b,s=fixture([high|(bit<<4)|15,0x12,offset&255],pc=pc,p=flags)
                b[0x12]=value
                taken=bool(value&(1<<bit))==bool(high)
                dest=(pc+3+offset)&65535 if taken else pc+3
                cost=5+(1 if taken else 0)+(1 if taken and (dest^ (pc+3))&0xff00 else 0)
                step(c,cost)
                assert (s.pc,s.p,b[0x12])==(dest,flags,value)
print("PASS: 64 RMB/SMB and 192 BBR/BBS cases, taken/not-taken and page crossing")

# BRK signature, stack frame, RTI, IRQ/NMI priority and wait/stop.
c,b,s=fixture([0x00,0x99,0xea],p=U|D|C)
b[0x9100]=0x40
step(c,7)
assert (s.pc,s.sp,s.p)==(0x9100,0xfc,U|I|C)
assert (b[0x1ff],b[0x1fe],b[0x1fd])==(0x80,2,U|B|D|C)
step(c,6)
assert (s.pc,s.sp,s.p)==(0x8002,0xff,U|D|C)

for masked in (False,True):
    c,b,s=fixture([0xcb,0xea],p=U|(I if masked else 0))
    step(c,3)
    assert s.waiting and s.pc==0x8001
    step(c,1)
    assert s.waiting and s.pc==0x8001
    b.irq=True
    step(c,2 if masked else 7)
    assert not s.waiting and s.pc==(0x8002 if masked else 0x9100)
    if not masked:
        assert (b[0x1ff],b[0x1fe],b[0x1fd])==(0x80,1,U)
c,b,s=fixture([0xcb,0xea],p=U|I|D)
step(c,3)
b.irq=True
assert c.step(nmi=True)==7
assert (s.pc,s.waiting,s.p)==(0x9000,0,U|I)
assert b[0x1fd]==U|I|D

c,b,s=fixture([0xdb,0xea],p=U)
step(c,3)
assert s.stopped and s.pc==0x8001
b.irq=True
assert c.step(nmi=True)==1
assert s.stopped and s.pc==0x8001
b.irq=False
c=NativeCPU(LIB,b)
assert not c.state.stopped and c.state.pc==0x8000
print("PASS: BRK/RTI stack frame, IRQ and NMI wake, WAI and reset-only STP")
