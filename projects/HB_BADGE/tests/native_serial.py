# SPDX-License-Identifier: GPL-3.0-only
"""Drive the emulated physical IRQ pin and decode physical TX latch changes."""
import sys
from pathlib import Path
from hb_badge.bus import BadgeBus
from hb_badge.native import NativeCPU
from hb_badge.serial import decode_tx, encode_rx

library=Path(sys.argv[2]).resolve()
rom=Path(sys.argv[1]).read_bytes()
# Half-duplex terminal: leave time for each echoed frame.
for ram_size, phase in ((2048,0),(16384,37),(32768,73)):
    bus=BadgeBus(rom,ram_size)
    data=bytes([0,255,0x55,0xaa,0x80,1,13,65])
    events=[]
    for index, value in enumerate(data):
        events+=encode_rx(bytes([value]),100000+phase+7000*index)
    bus.load_rx_schedule(events)
    cpu=NativeCPU(library,bus)
    while cpu.state.cycles < 100000+phase+7000*len(data):
        cpu.step()
    actual,errors=decode_tx(bus.tx_edges,cpu.state.cycles)
    assert (actual,errors)==(b"HB_BADGE\r\n"+data,0),(ram_size,phase,actual,errors)
    print(f"PASS: native firmware IRQ RX and serial echo, {ram_size//1024} KiB RAM, {len(data)} bytes")

# Cover every possible byte through native ROM RX/TX, varying phase relative
# to the polling loop, and verify recovery after an invalid low stop bit.
bus=BadgeBus(rom)
data=bytes(range(256))
events=[]
for index,value in enumerate(data):
    events+=encode_rx(bytes([value]),100000+7001*index)
bad_start=100000+7001*len(data)
bad=encode_rx(b"\xff",bad_start)
bad[-1]=(bad[-1][0],0)
bad.append((bad_start+2500,1))
events+=bad
events+=encode_rx(b"Z",bad_start+9000)
bus.load_rx_schedule(events)
cpu=NativeCPU(library,bus)
while cpu.state.cycles < bad_start+16000:
    cpu.step()
actual,errors=decode_tx(bus.tx_edges,cpu.state.cycles)
assert (actual,errors)==(b"HB_BADGE\r\n"+data+b"Z",0),(len(actual),errors,actual[-10:])
print("PASS: native IRQ firmware echoed all 256 bytes and rejected malformed stop bit")
