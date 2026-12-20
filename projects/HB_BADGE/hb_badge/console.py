# SPDX-License-Identifier: GPL-3.0-only
"""Native badge console model: real CPU, latch LEDs and timed serial frames."""
from bisect import bisect_right

from .bus import BadgeBus
from .native import NativeCPU
from .serial import encode_rx

# A B C D E F G as wired to D3 D2 D1 D4 D0 D5 D6.
SEGMENTS = (3, 2, 1, 4, 0, 5, 6)


class DisplayBus(BadgeBus):
    """Instruction-boundary latch observation; approximate visual persistence."""
    persistence = 40000  # 20 ms of simulated 2 MHz time

    def __init__(self, rom, ram_size=32768):
        super().__init__(rom, ram_size)
        self.last_lit = [[-self.persistence - 1] * 7 for _ in range(8)]

    def _active(self, bank, bit):
        return not (self.address_latch & (1 << bank)) and bool(self.data_latch & (1 << bit))

    def __setitem__(self, addr, value):
        if addr & 0x8000:
            for bank in range(8):
                if not (self.address_latch & (1 << bank)):
                    for bit in range(7):
                        if self.data_latch & (1 << bit):
                            self.last_lit[bank][bit] = self.cycle
        super().__setitem__(addr, value)

    def lights(self, cycle=None):
        now = self.cycle if cycle is None else cycle
        return tuple(tuple(self._active(bank, bit) or now - t < self.persistence
                           for bit, t in enumerate(bits))
                     for bank, bits in enumerate(self.last_lit))


class SerialCollector:
    """Incremental 8N1 decoder; preserve partial frames across GUI chunks."""
    bit = 2000000 / 9600

    def __init__(self):
        self.cursor = 0.0
        self.errors = 0

    def collect(self, edges, end_cycle):
        times = [t for t, _ in edges]
        levels = [v for _, v in edges]
        out = bytearray()
        def at(t):
            i = bisect_right(times, t) - 1
            return levels[i] if i >= 0 else 0
        i = 1
        while i < len(edges):
            t, level = edges[i]
            if level or levels[i-1] != 1 or t < self.cursor:
                i += 1
                continue
            if end_cycle < t + 9.5 * self.bit:
                break
            if at(t + .5 * self.bit) or not at(t + 9.5 * self.bit):
                self.errors += 1
            else:
                out.append(sum(at(t+(1.5+n)*self.bit) << n for n in range(8)))
                self.cursor = t + 9.6 * self.bit
            i += 1
        # Keep the preceding edge for the next falling edge.
        del edges[:max(0, i-1)]
        return bytes(out)


class BadgeMachine:
    def __init__(self, rom, library, ram_size=32768):
        self.rom = bytes(rom)
        self.library = library
        self.ram_size = ram_size
        self.reset()

    def reset(self):
        self.bus = DisplayBus(self.rom, self.ram_size)
        self.cpu = NativeCPU(self.library, self.bus)
        self.collector = SerialCollector()
        self.last_key = -9000

    @property
    def state(self):
        return self.cpu.state

    def send(self, data):
        data = bytes(data)
        if not data:
            return
        if len(data) > 512:
            raise ValueError("Send at most 512 bytes at once")
        if self.bus.rx_cycle != len(self.bus.rx_schedule):
            raise ValueError("Serial input is still transmitting")
        if not self.bus.tx or (self.bus.tx_edges and self.state.cycles - self.bus.tx_edges[-1][0] < 2400):
            raise ValueError("Firmware is transmitting; wait for output to finish")
        t = max(self.state.cycles + 2000, self.last_key + 9000)
        events = []
        for key in data:
            events.extend(encode_rx(bytes([key]), t))
            self.last_key = t
            t += 9000
        self.bus.load_rx_schedule(events)

    def advance(self, cycles=24000, single=False):
        limit = self.state.cycles + cycles
        while self.state.cycles < limit:
            self.cpu.step()
            if single:
                break
        return self.collector.collect(self.bus.tx_edges, self.state.cycles)
