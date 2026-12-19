# SPDX-License-Identifier: GPL-3.0-only
import sys
from pathlib import Path
from py65.devices.mpu65c02 import MPU
from hb_badge.bus import BadgeBus
from hb_badge.serial import decode_tx

rom = Path(sys.argv[1]).read_bytes()
assert len(rom) == 32768
bus = BadgeBus(rom)
cpu = MPU(memory=bus, pc=None)
cpu.reset()
assert cpu.pc == 0x8000
for _ in range(6):
    bus.cycle = cpu.processorCycles
    cpu.step()
assert (bus.address_latch, bus.data_latch, bus.tx) == (0xfd, 0x88, 1)
for _ in range(40000):
    bus.cycle = cpu.processorCycles
    cpu.step()
data, errors = decode_tx(bus.tx_edges, cpu.processorCycles)
assert data == b"HB_BADGE\r\n", (data, errors)
assert errors == 0
print("PASS: 32 KiB ROM executed on reference 65C02 and emitted real 9600-baud TX bytes:", repr(data))
