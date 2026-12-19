# SPDX-License-Identifier: GPL-3.0-only
import unittest
from hb_badge.bus import BadgeBus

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
