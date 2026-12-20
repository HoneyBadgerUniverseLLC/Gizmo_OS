# SPDX-License-Identifier: GPL-3.0-only
import unittest
from hb_badge.console import DisplayBus, SerialCollector, SEGMENTS
from hb_badge.serial import encode_rx

class ConsoleTests(unittest.TestCase):
    def test_latch(self):
        b=DisplayBus(bytes(32768))
        b[0x80fd]=0x88
        self.assertTrue(b.lights()[1][SEGMENTS[0]])
        self.assertEqual(sum(map(sum,b.lights())),1)
        b.advance_rx(200)
        b[0x80ff]=0x80
        self.assertTrue(b.lights()[1][3])
        b.advance_rx(40200)
        self.assertEqual(sum(map(sum,b.lights())),0)
        b[0x80bf]=0x7f
        self.assertEqual(sum(b.lights()[6]),7)
        b[0x80fe]=0x80
        self.assertEqual(sum(b.lights()[0]),0)
    def test_incremental_frames(self):
        edges=[(0,1)]
        level=1
        for cycle,n in encode_rx(b"HELLO\x00\xff",2000):
            if n!=level:
                edges.append((cycle,n))
                level=n
        d=SerialCollector()
        pending=[]
        result=b""
        for end in range(0,24000,137):
            while edges and edges[0][0]<=end:
                pending.append(edges.pop(0))
            result+=d.collect(pending,end)
        self.assertEqual(result,b"HELLO\x00\xff")
        self.assertEqual(d.errors,0)
        self.assertLessEqual(len(pending),1)
