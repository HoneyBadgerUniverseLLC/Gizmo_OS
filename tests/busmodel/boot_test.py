#!/usr/bin/env python3
"""Boot the native 65C02 kernel in the host bus model.

Build the kernel first (`sh kernel/build.sh`), then run this test. It loads
the kernel image into the model, releases reset, and asserts the kernel
prints its banner through the RIA console window ($FFE0/$FFE1) and then
stays in its idle loop. This validates the independent boot path — reset
vectors, console ABI and kernel code — without stock firmware.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(__file__))

from cpu6502 import Cpu
from machine import Machine

BANNER = b"GizmoOS native kernel\r\n"
MAX_STEPS = 100_000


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

    last_pc = None
    for _ in range(MAX_STEPS):
        before = cpu.pc
        cpu.step()
        if machine.ria.tx.endswith(BANNER):
            break
        # Idle loop detected: BRA $FE repeats at the same address forever.
        if cpu.pc == before and cpu.pc == last_pc:
            break
        last_pc = before
    else:
        sys.exit("kernel did not emit banner within step limit")

    assert machine.ria.tx == BANNER, (
        f"banner mismatch: {machine.ria.tx!r} != {BANNER!r}"
    )
    print("PASS: kernel booted at 0x0200 and printed:", BANNER)
    print(f"      console bytes: {machine.ria.tx!r}")
    print(f"      cpu halt pc:   0x{cpu.pc:04X} (idle loop)")


if __name__ == "__main__":
    main()
