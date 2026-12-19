# SPDX-License-Identifier: GPL-3.0-only
"""Native compiled CPU tests: real ROM and independent IRQ fixture."""
import sys
from pathlib import Path
from hb_badge.bus import BadgeBus
from hb_badge.native import NativeCPU
from hb_badge.serial import decode_tx

library = Path(sys.argv[2]).resolve()
rom = Path(sys.argv[1]).read_bytes()
assert len(rom) == 32768
for ram_size in (2048, 16384, 32768):
    bus = BadgeBus(rom, ram_size)
    cpu = NativeCPU(library, bus)
    assert cpu.state.pc == 0x8000
    for _ in range(6):
        cpu.step()
    assert (bus.address_latch, bus.data_latch, bus.tx) == (0xfd, 0x88, 1)
    for _ in range(40000):
        cpu.step()
    data, errors = decode_tx(bus.tx_edges, cpu.state.cycles)
    assert (data, errors) == (b"HB_BADGE\r\n", 0), (data, errors)
    assert cpu.state.sp == 0xff
    print(f"PASS: independent native C CPU booted 32 KiB ROM ({ram_size//1024} KiB RAM): {data!r}")

# CLI; BRA -2. ISR: INC $20; RTI. Active-low level must trigger
# only during the scheduled low phase. ROM offsets are relative to $8000.
test_rom = bytearray([0xff])*32768
test_rom[0:3] = bytes([0x58, 0x80, 0xfe])
test_rom[0x100:0x103] = bytes([0xe6, 0x20, 0x40])
test_rom[0x7ffc:0x8000] = bytes([0,0x80,0,0x81])
bus = BadgeBus(test_rom)
bus.load_rx_schedule([(100,0),(300,1)])
cpu = NativeCPU(library,bus)
while cpu.state.cycles < 90:
    cpu.step()
assert bus[0x20] == 0
while cpu.state.cycles < 350:
    cpu.step()
count=bus[0x20]
assert count > 0 and cpu.state.sp == 0xff
while cpu.state.cycles < 1000:
    cpu.step()
assert bus[0x20] == count and cpu.state.sp == 0xff
print(f"PASS: native level-sensitive IRQ, {count} ISR executions, stack recovered")

# Unknown opcodes trap rather than silently execute.
bad=bytearray(test_rom); bad[0]=0x02
cpu=NativeCPU(library,BadgeBus(bad))
try:
    cpu.step()
except NotImplementedError:
    print("PASS: unsupported opcode traps")
else:
    raise AssertionError("unsupported opcode silently executed")
