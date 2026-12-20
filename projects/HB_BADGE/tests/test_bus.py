# SPDX-License-Identifier: GPL-3.0-only
import unittest
from hb_badge.bus import BadgeBus
from hb_badge.serial import encode_rx

class BusTests(unittest.TestCase):
    def test_ram_mirror(self):
        bus = BadgeBus(bytes(8192), 2048)
        bus[1] = 42
        self.assertEqual(bus[0x3801], 42)
        self.assertEqual(bus[0x4001], 255)

    def test_ram_32k(self):
        bus = BadgeBus(bytes(32768), 32768)
        bus[1] = 3
        bus[0x4001] = 9
        self.assertEqual((bus[1], bus[0x4001]), (3, 9))

    def test_rom_mirror(self):
        bus = BadgeBus(bytes([42]) + bytes(8191))
        self.assertEqual([bus[x] for x in (0x8000, 0xa000, 0xc000, 0xe000)], [42]*4)

    def test_rom_write_latches_not_rom(self):
        bus = BadgeBus(bytes(32768))
        bus[0x95fd] = 0x88
        self.assertEqual((bus.address_latch, bus.data_latch, bus.tx), (0xfd, 0x88, 1))
        self.assertEqual(bus[0x95fd], 0)

    def test_bad_sizes(self):
        with self.assertRaises(ValueError):
            BadgeBus(bytes(4096))

    def test_tx_is_driven_by_all_rom_writes(self):
        bus = BadgeBus(bytes(8192))
        bus.cycle = 100
        bus[0xa123] = 0x80
        bus.cycle = 200
        bus[0xfffe] = 0
        self.assertEqual(bus.tx_edges, [(100, 1), (200, 0)])


    def test_rx_all_bytes(self):
        data = bytes(range(256))
        start = 1000
        events = encode_rx(data, start)
        self.assertEqual(len(events), 2560)
        bus = BadgeBus(bytes(8192))
        bus.load_rx_schedule(events)
        bus.advance_rx(start - 1)
        self.assertFalse(bus.irq)
        for index, byte in enumerate(data):
            bits = [0, *[(byte >> n) & 1 for n in range(8)], 1]
            for offset, value in enumerate(bits):
                bit_index = index * 10 + offset
                cycle, level = events[bit_index]
                self.assertEqual(level, value)
                self.assertLessEqual(abs((cycle-start)*9600-bit_index*2_000_000), 4800)
                bus.advance_rx(cycle)
                self.assertEqual(bus.rx_level, value)
                self.assertEqual(bus.irq, not value)
        bus.advance_rx(events[-1][0] + 10000)
        self.assertFalse(bus.irq)

    def test_rx_frame_boundaries(self):
        events = encode_rx(b"\x00\x55\xff", 100)
        self.assertEqual(events[0], (100, 0))
        self.assertEqual(events[9][1], 1)
        self.assertEqual(events[10][1], 0)
        self.assertEqual(events[19][1], 1)
        self.assertEqual(events[20][1], 0)
        self.assertEqual(events[29][1], 1)
        self.assertEqual(encode_rx(b""), [])

    def test_rx_irq_level_and_invalid_events(self):
        bus = BadgeBus(bytes(8192))
        bus.load_rx_schedule([(100, 0), (200, 1)])
        bus.advance_rx(99)
        self.assertFalse(bus.irq)
        bus.advance_rx(100)
        self.assertTrue(bus.irq)
        bus.advance_rx(199)
        self.assertTrue(bus.irq)
        bus.advance_rx(200)
        self.assertFalse(bus.irq)
        with self.assertRaises(ValueError):
            bus.advance_rx(199)
        for events in ([(199, 0)], [(200, 0), (200, 1)], [(201, 2)]):
            with self.assertRaises(ValueError):
                bus.load_rx_schedule(events)
        self.assertFalse(bus.irq)

    def test_rx_bad_timing(self):
        for args in ((-1, 2000000, 9600), (0, 2000000, 0), (0, 1, 2)):
            with self.assertRaises(ValueError):
                encode_rx(b"A", *args)
