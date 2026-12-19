# SPDX-License-Identifier: GPL-3.0-only
"""Memory decoding and output latches based on documented hardware."""
class BadgeBus:
    def __init__(self, rom: bytes, ram_size: int = 32768):
        if len(rom) not in (8192, 16384, 32768):
            raise ValueError("ROM must be 8, 16 or 32 KiB")
        if ram_size not in (2048, 16384, 32768):
            raise ValueError("RAM must be 2, 16 or 32 KiB")
        self.rom = bytes(rom)
        self.ram = bytearray(ram_size)
        self.address_latch = 0
        self.data_latch = 0
        self.tx_edges = []
        self.cycle = 0

    @property
    def tx(self):
        return (self.data_latch >> 7) & 1

    def __getitem__(self, addr):
        addr &= 0xffff
        if addr >= 0x8000:
            return self.rom[(addr - 0x8000) % len(self.rom)]
        if addr < 0x4000 or len(self.ram) == 32768:
            return self.ram[addr % len(self.ram)]
        return 0xff  # deterministic open-bus approximation

    def __setitem__(self, addr, value):
        addr &= 0xffff
        value &= 0xff
        if addr >= 0x8000:
            old = self.tx
            self.address_latch = addr & 0xff
            self.data_latch = value
            if old != self.tx:
                self.tx_edges.append((self.cycle, self.tx))
        elif addr < 0x4000 or len(self.ram) == 32768:
            self.ram[addr % len(self.ram)] = value
