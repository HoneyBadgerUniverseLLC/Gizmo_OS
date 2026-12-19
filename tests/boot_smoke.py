import sys
from pathlib import Path
from py65.devices.mpu65c02 import MPU
from hb_badge.bus import BadgeBus

rom = Path(sys.argv[1]).read_bytes()
assert len(rom) == 32768
bus = BadgeBus(rom)
cpu = MPU(memory=bus, pc=None)
cpu.reset()
assert cpu.pc == 0x8000
for _ in range(12):
    cpu.step()
assert (bus.address_latch, bus.data_latch, bus.tx) == (0xfd, 0x88, 1)
print("PASS: real 65C02 instructions executed from 32 KiB ROM; latch test reached")
