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
    assert 0xfb <= cpu.state.sp <= 0xff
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


# Explicit machine-code fixture for loads/stores, stack, jump and flags.
program = bytes([0xa5,0x10, 0xad,0x12,0x00, 0xa6,0x14, 0xa4,0x15,
                 0x86,0x16, 0x84,0x17, 0x64,0x18, 0x48, 0x4c,0x00,0x81])
fixture = bytearray([0xff])*32768
fixture[:len(program)] = program
fixture[0x100:0x103] = bytes([0xa9,0x00,0x68])
fixture[0x7ffc:0x7ffe] = bytes([0,0x80])
bus = BadgeBus(fixture)
for addr, value in [(0x10,0x55),(0x12,0xaa),(0x14,0x33),(0x15,0x77),(0x18,0xff)]:
    bus[addr] = value
cpu = NativeCPU(library,bus)
for i, cost in enumerate([3,4,3,3,3,3,3,3,3]):
    assert cpu.step() == cost, i
assert (cpu.state.a,cpu.state.x,cpu.state.y,cpu.state.pc,cpu.state.sp) == (0xaa,0x33,0x77,0x8100,0xfe)
assert [bus[x] for x in (0x16,0x17,0x18,0x1ff)] == [0x33,0x77,0,0xaa]
assert cpu.state.cycles == 28
assert cpu.step() == 2 and cpu.state.p & 2
assert cpu.step() == 4 and cpu.state.a == 0xaa
assert cpu.state.p & 0x80 and not cpu.state.p & 2
assert cpu.state.sp == 0xff and cpu.state.cycles == 34
print("PASS: ten added load/store/stack/jump opcodes with flags and cycles")
