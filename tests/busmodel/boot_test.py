#!/usr/bin/env python3
"""Boot the native 65C02 kernel in the host bus model.

Build the kernel first (`sh kernel/build.sh`), then run this test. It loads
the kernel image into the model, releases reset, and asserts the kernel
prints its banner through the RIA console window ($FFE0/$FFE1) and then
starts the native shell. This validates the independent boot path — reset
vectors, console ABI and kernel code — without stock firmware.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(__file__))

from cpu6502 import Cpu
from machine import Machine

BANNER = b"GizmoOS native kernel\r\n"
MAX_STEPS = 100_000


def run_until(cpu, machine, stop):
    """Step the CPU until stop() is true or the step limit is reached."""
    last_pc = None
    for _ in range(MAX_STEPS):
        before = cpu.pc
        cpu.step()
        if stop():
            return True
        if cpu.pc == before and cpu.pc == last_pc:
            break
        last_pc = before
    return stop()


def main():
    kernel_bin = os.path.join(
        os.path.dirname(__file__), "..", "..", "build", "kernel", "gizmo-kernel.bin"
    )
    kernel_bin = os.path.abspath(kernel_bin)
    if not os.path.exists(kernel_bin):
        sys.exit(f"missing {kernel_bin}; run `sh kernel/build.sh` first")

    image = open(kernel_bin, "rb").read()
    machine = Machine()
    reset_vector = machine.load_image(image)
    assert reset_vector == 0x0200, f"unexpected reset vector 0x{reset_vector:04X}"

    cpu = Cpu(machine.read, machine.write)
    cpu.reset()
    assert cpu.pc == 0x0200, f"cpu reset to 0x{cpu.pc:04X}, expected 0x0200"

    # Boot: the kernel prints its banner and settles into the RX poll loop.
    assert run_until(cpu, machine, lambda: machine.ria.tx.endswith(BANNER)), \
        "kernel did not emit banner within step limit"
    assert machine.ria.tx == BANNER, (
        f"banner mismatch: {machine.ria.tx!r} != {BANNER!r}"
    )

    prompt = b"gizmo> "
    assert run_until(cpu, machine, lambda: machine.ria.tx.endswith(prompt))
    def command(data, expected):
        start = len(machine.ria.tx)
        sp = cpu.sp
        machine.ria.feed_rx(data)
        assert run_until(cpu, machine, lambda: len(machine.ria.tx) > start and machine.ria.tx.endswith(prompt)), data
        assert machine.ria.tx[start:] == expected + prompt, (data, machine.ria.tx[start:])
        assert cpu.sp == sp, (data, sp, cpu.sp)
    command(b"help\r", b"help\r\nhelp  version  about  sysinfo  echo [text]  clear\r\nascii  calc HH+HH  nim\r\nls  cd PATH  cat PATH  stat PATH  mount  df  pwd\r\nrun NAME  apps  pkg list\r\nwrite NAME text  del NAME  ren OLD NEW\r\ncoproc  cpget\r\nhelp utils  (Unix-style utilities)\r\n")
    command(b"VeRsIoN\r\n", b"VeRsIoN\r\nGizmoOS 0.1.0-dev / ABI 1.0\r\n")
    command(b"about\n", b"about\r\nGizmoOS - Honey Badger Universe LLC\r\n")
    command(b"sysinfo\r", b"sysinfo\r\nRP6502 / W65C02S / native kernel / USB console\r\n")
    command(b"echo Hello\r", b"echo Hello\r\nHello\r\n")
    command(b"echx\x08o OK\r", b"echx\x08 \x08o OK\r\nOK\r\n")
    command(b"echo bad\x03", b"echo bad^C\r\n")
    command(b"echo\r", b"echo\r\n")
    command(b"clear\r", b"clear\r\n\x1b[2J\x1b[H")
    command(b"bogus\r", b"bogus\r\nUnknown command. Try help.\r\n")
    command(b"echo " + b"x" * 58 + b"\r", b"echo " + b"x" * 58 + b"\r\n" + b"x" * 58 + b"\r\n")
    command(b"echo " + b"x" * 60 + b"\r", b"echo " + b"x" * 58 + b"\x07\r\nLine too long (63 chars).\r\n")
    command(b"\r", b"\r\n")
    command(b"calc 2a+10\r", b"calc 2a+10\r\n3A\r\n")
    command(b"CALC FF+01\r", b"CALC FF+01\r\n00\r\n")
    command(b"calc 00-01\r", b"calc 00-01\r\nFF\r\n")
    command(b"calc GG+10\r", b"calc GG+10\r\nUsage: calc HH+HH or HH-HH (8-bit hex, wraps).\r\n")
    command(b"calc 00*01\r", b"calc 00*01\r\nUsage: calc HH+HH or HH-HH (8-bit hex, wraps).\r\n")
    command(b"calc\r", b"calc\r\nUsage: calc HH+HH or HH-HH (8-bit hex, wraps).\r\n")
    chart = b"".join(f"{base:02X}: ".encode() + bytes(range(base, min(base+16, 127))) + b"\r\n" for base in range(32, 127, 16))
    command(b"ascii\r", b"ascii\r\n" + chart)
    intro = b"nim\r\nNim: take 1-3 stones. Last stone wins. Q quits.\r\n"
    def turn(n):
        return f"Stones: {n}. Take 1-3 or Q: ".encode()
    command(b"nim\rQ", intro + turn(15) + b"\r\nGame ended.\r\n")
    command(b"nim\r\n9q", intro + turn(15) + b"\r\nInvalid move. Try again: \r\nGame ended.\r\n")
    command(b"nim\r1111", intro + turn(15) + b"1\r\nComputer takes 2\r\n" + turn(12) + b"1\r\nComputer takes 3\r\n" + turn(8) + b"1\r\nComputer takes 3\r\n" + turn(4) + b"1\r\nComputer takes 3\r\nComputer wins.\r\n")
    command(b"nim\r3333", intro + turn(15) + b"3\r\nComputer takes 1\r\n" + turn(11) + b"3\r\nComputer takes 1\r\n" + turn(7) + b"3\r\nComputer takes 1\r\n" + turn(3) + b"3\r\nYou win!\r\n")
    command(b"nim\r\x03", intro + turn(15) + b"\r\nGame ended.\r\n")
    command(b"echo back\r", b"echo back\r\nback\r\n")
    print("PASS: native shell and built-in apps: 26 cases, bounded editing and stable stack")


if __name__ == "__main__":
    main()
