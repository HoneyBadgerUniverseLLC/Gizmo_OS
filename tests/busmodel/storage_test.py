#!/usr/bin/env python3
"""Native 65C02 shell transcript for the read-only storage service.

The kernel shell runs on the host bus model and talks to the real firmware
storage service (storage_service.c + fat_ro.c) through the XRAM mailbox, so
this checks the register protocol, the 65C02 command code and the FAT reader
together. No USB stack or hardware is involved.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(__file__))

from cpu6502 import Cpu
from machine import Machine
from storage_model import StorageModel, make_volume

BANNER = b"GizmoOS native kernel\r\n"
PROMPT = b"gizmo> "
MAX_STEPS = 400_000


def run_until(cpu, machine, stop):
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
    kernel_bin = os.path.abspath(os.path.join(
        os.path.dirname(__file__), "..", "..", "build", "kernel", "gizmo-kernel.bin"))
    if not os.path.exists(kernel_bin):
        sys.exit(f"missing {kernel_bin}; run `sh kernel/build.sh` first")

    machine = Machine()
    image = open(kernel_bin, "rb").read()
    machine.load_image(image)
    storage = StorageModel(make_volume())
    machine.ria.storage = storage

    cpu = Cpu(machine.read, machine.write)
    cpu.reset()
    assert cpu.pc == 0x0200
    assert run_until(cpu, machine, lambda: machine.ria.tx.endswith(BANNER))
    assert run_until(cpu, machine, lambda: machine.ria.tx.endswith(PROMPT))

    def command(data, expected):
        start = len(machine.ria.tx)
        sp = cpu.sp
        machine.ria.feed_rx(data)
        assert run_until(
            cpu, machine,
            lambda: len(machine.ria.tx) > start and machine.ria.tx.endswith(PROMPT)), data
        got = bytes(machine.ria.tx[start:])
        assert got == data.replace(b"\r", b"\r\n") + expected + PROMPT, (data, got)
        assert cpu.sp == sp, (data, sp, cpu.sp)

    help_text = (b"help  version  about  sysinfo  echo [text]  clear\r\n"
                 b"ascii  calc HH+HH  nim\r\n"
                 b"ls  cat NAME  stat NAME  mount  df  pwd\r\n")
    command(b"help\r", help_text)

    listing = (b"HELLO.TXT    700 F\r\n"
               b"EMPTY.TXT    0 F\r\n"
               b"SUBDIR       dir\r\n"
               b"CTRL.BIN     12 F\r\n"
               b"ONE.TXT      1 F\r\n")
    command(b"ls\r", listing)
    command(b"ls extra\r", b"ls: no arguments; root directory only.\r\n")

    command(b"stat HELLO.TXT\r", b"HELLO.TXT: 700 bytes, file, attr 20\r\n")
    command(b"stat hello.txt\r", b"hello.txt: 700 bytes, file, attr 20\r\n")
    command(b"stat SUBDIR\r", b"SUBDIR: directory, attr 10\r\n")
    command(b"stat NOPE.TXT\r", b"stat NOPE.TXT: not found\r\n")

    content = b"A" * 512 + b"B" * 188
    command(b"cat HELLO.TXT\r", content)
    command(b"cat CTRL.BIN\r", b"\\x01\\x1B[31mred\\x00\\x7F\n")
    command(b"cat EMPTY.TXT\r", b"")
    command(b"cat NOPE.TXT\r", b"cat NOPE.TXT: not found\r\n")
    command(b"cat SUBDIR\r", b"cat SUBDIR: is a directory; use ls\r\n")
    command(b"cat BADNAME.TXTX\r", b"cat BADNAME.TXTX: invalid 8.3 name\r\n")

    info = b"GizmoOS storage v1.2: 5000 sectors, FAT16, mounted read-only\r\n"
    command(b"df\r", info)
    command(b"mount\r", info)
    command(b"pwd\r", b"pwd: /\r\n")

    # The CPU must tolerate observing the busy flag before completion.
    machine.ria.storage_poll_delay = 2
    command(b"stat ONE.TXT\r", b"ONE.TXT: 1 bytes, file, attr 20\r\n")
    machine.ria.storage_poll_delay = 0

    # Removing the medium is reported, not guessed.
    storage.set_present(False)
    command(b"ls\r", b"ls: no USB media\r\n")
    command(b"df\r", b"GizmoOS storage v1.2: no USB media\r\n")

    # A build without the service reports honestly rather than hanging.
    machine.ria.storage = None
    command(b"df\r", b"df: not supported\r\n")

    storage.close()
    print("PASS: native storage transcript: ls, stat, cat, df, mount, pwd, "
          "busy polling and media removal")


if __name__ == "__main__":
    main()
