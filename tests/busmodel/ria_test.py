#!/usr/bin/env python3
"""Unit tests for the RIA register-window model.

Covers the XRAM windows (RW0/RW1 data, step and address), the XSTACK and
the IRQ acknowledge semantics that the native kernel and drivers rely on.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(__file__))

from machine import Ria


def test_rw_window():
    ria = Ria()
    # RW0: set address, step, then write three bytes and read them back.
    ria.write(0x06, 0x00)  # addr low
    ria.write(0x07, 0x80)  # addr high -> 0x8000
    ria.write(0x05, 1)  # step +1
    ria.write(0x04, 0xAA)  # write 0xAA at 0x8000, advance to 0x8001
    ria.write(0x04, 0xBB)  # write at 0x8001
    assert ria.xram[0x8000] == 0xAA
    assert ria.xram[0x8001] == 0xBB
    # Reset address and read back.
    ria.write(0x06, 0x00)
    ria.write(0x07, 0x80)
    assert ria.read(0x04) == 0xAA
    assert ria.read(0x04) == 0xBB


def test_rw_negative_step():
    ria = Ria()
    ria.write(0x06, 0x03)
    ria.write(0x07, 0x00)  # 0x0003
    ria.write(0x05, 0xFF)  # step -1
    ria.write(0x04, 0x11)  # at 0x0003, advance to 0x0002
    ria.write(0x04, 0x22)  # at 0x0002
    assert ria.xram[0x0003] == 0x11
    assert ria.xram[0x0002] == 0x22


def test_xstack():
    ria = Ria()
    ria.write(0x0C, 0x41)
    ria.write(0x0C, 0x42)
    assert ria.read(0x0C) == 0x42  # LIFO
    assert ria.read(0x0C) == 0x41


def test_irq_ack():
    ria = Ria()
    ria.regs[0x10] = 0x40  # SIGINT pending
    assert ria.read(0x10) == 0x40
    assert ria.read(0x10) == 0  # read acknowledges


def main():
    for name, fn in sorted(globals().items()):
        if name.startswith("test_"):
            fn()
            print(f"PASS {name}")
    print("RIA register-window model tests passed")


if __name__ == "__main__":
    main()
