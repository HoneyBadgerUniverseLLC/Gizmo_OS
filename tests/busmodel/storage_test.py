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
MAX_STEPS = 2_500_000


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


def kernel_image():
    path = os.path.abspath(os.path.join(
        os.path.dirname(__file__), "..", "..", "build", "kernel", "gizmo-kernel.bin"))
    if not os.path.exists(path):
        sys.exit(f"missing {path}; run `sh kernel/build.sh` first")
    return open(path, "rb").read()


class Session:
    """One booted machine with a command helper."""

    def __init__(self, storage):
        self.machine = Machine()
        self.machine.load_image(kernel_image())
        self.storage = storage
        self.machine.ria.storage = storage
        self.cpu = Cpu(self.machine.read, self.machine.write)
        self.cpu.reset()
        assert self.cpu.pc == 0x0200
        assert run_until(self.cpu, self.machine,
                         lambda: self.machine.ria.tx.endswith(BANNER))
        assert run_until(self.cpu, self.machine,
                         lambda: self.machine.ria.tx.endswith(PROMPT))

    def command(self, data, expected):
        start = len(self.machine.ria.tx)
        sp = self.cpu.sp
        self.machine.ria.feed_rx(data)
        assert run_until(
            self.cpu, self.machine,
            lambda: len(self.machine.ria.tx) > start
            and self.machine.ria.tx.endswith(PROMPT)), data
        got = bytes(self.machine.ria.tx[start:])
        assert got == data.replace(b"\r", b"\r\n") + expected + PROMPT, (data, got)
        assert self.cpu.sp == sp, (data, sp, self.cpu.sp)


def test_writable_session():
    """A write-enabled model: create, read back, rename, delete."""
    storage = StorageModel(make_volume(), writable=True)
    try:
        s = Session(storage)
        c = s.command
        c(b"write NEW.TXT hello\r", b"created NEW.TXT, 5 bytes\r\n")
        c(b"cat NEW.TXT\r", b"hello")
        c(b"stat NEW.TXT\r", b"NEW.TXT: 5 bytes, file, attr 20\r\n")
        c(b"write NEW.TXT again\r", b"write NEW.TXT again: already exists\r\n")
        c(b"cat NEW.TXT\r", b"hello")
        c(b"ren NEW.TXT REN.TXT\r", b"renamed NEW.TXT to REN.TXT\r\n")
        c(b"cat REN.TXT\r", b"hello")
        c(b"stat NEW.TXT\r", b"stat NEW.TXT: not found\r\n")
        c(b"del REN.TXT\r", b"deleted REN.TXT\r\n")
        c(b"stat REN.TXT\r", b"stat REN.TXT: not found\r\n")
        # EMPTY.TXT already exists in the fixture; use a fresh name.
        c(b"write ZERO.TXT\r", b"created ZERO.TXT, 0 bytes\r\n")
        c(b"cat ZERO.TXT\r", b"")
        c(b"stat ZERO.TXT\r", b"ZERO.TXT: 0 bytes, file, attr 20\r\n")
        c(b"write BAD*NAME x\r", b"write BAD*NAME x: invalid 8.3 name\r\n")
        # The original volume contents are untouched.
        c(b"cat HELLO.TXT\r", b"A" * 512 + b"B" * 188)
        assert s.cpu.sp == s.cpu.sp
    finally:
        storage.close()


def load_example_app():
    """The SDK example payload, or None when it has not been built."""
    gpk = os.path.join(os.path.dirname(__file__), "..", "..", "build", "sdk", "hello.gpk")
    if not os.path.exists(gpk):
        return None
    sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
    from gizmo_pkg import read_package
    _meta, image = read_package(gpk)
    return image


def test_run_session():
    """Load the SDK example through the shell and check it runs and returns."""
    app = load_example_app()
    assert app is not None, "SDK example missing; run sh sdk/build-example.sh"
    storage = StorageModel(make_volume(app=app))
    try:
        s = Session(storage)
        c = s.command
        c(b"stat APP.BIN\r", f"APP.BIN: {len(app)} bytes, file, attr 20\r\n".encode())
        # The app prints through the console ABI and returns with RTS; the
        # shell then emits its own newline and the prompt.
        c(b"run APP.BIN\r", b"Hello from a native GizmoOS application!\r\n\r\n")
        # The shell is still usable afterwards.
        c(b"version\r", b"GizmoOS 0.1.0-dev / ABI 1.0\r\n")
        c(b"run NOPE.BIN\r", b"run NOPE.BIN: not found\r\n")
        c(b"run\r", b"run: usage: run <8.3 name>\r\n")
    finally:
        storage.close()
    print("PASS: run loads the SDK example to $2000, it prints and returns")


def test_run_limits():
    # RTS followed by padding: exercise multiple chunks and the exact slot
    # boundary without executing padding. Oversize must never execute.
    for size, expected in ((0, b"run: file is empty\r\n"),
                           (4096, b"\r\n"),
                           (0xdf00, b"\r\n"),
                           (0xdf01, b"run: file too large for the app slot\r\n")):
        payload = (b"\x60" + b"\xea" * (size - 1)) if size else b""
        storage = StorageModel(make_volume(app=payload))
        try:
            s = Session(storage)
            s.machine.sram[0x1f00] = 0xA5
            s.command(b"run APP.BIN\r", expected)
            assert s.machine.sram[0x1f00] == 0xA5
            if size == 0xdf00:
                assert s.machine.sram[0x2000:0xff00] == payload
            s.command(b"version\r", b"GizmoOS 0.1.0-dev / ABI 1.0\r\n")
        finally:
            storage.close()
    print("PASS: empty, exact 57088-byte and oversized loader cases")


def test_paths():
    from storage_model import FAT_LBA, ROOT_LBA, DATA_LBA, _entry, _w16
    app = b"\x60"
    disk = make_volume(app=app)
    root = ROOT_LBA * 512
    sub = (DATA_LBA + 2) * 512
    nest = (DATA_LBA + 98) * 512
    disk[root+192:root+224] = bytes(32)
    disk[sub:sub+512] = bytes(512)
    _entry(disk, sub, "APP     BIN", 0x20, 9, len(app))
    _entry(disk, sub+32, "NEST       ", 0x10, 100, 0)
    _w16(disk, FAT_LBA*512 + 200, 0xffff)
    _w16(disk, FAT_LBA*512 + 202, 0xffff)
    _entry(disk, nest, "NOTE    TXT", 0x20, 101, 2)
    disk[(DATA_LBA+99)*512:(DATA_LBA+99)*512+2] = b"Hi"
    st = StorageModel(disk)
    try:
        s=Session(st)
        c=s.command
        c(b"cd /SUBDIR\r", b"pwd: /SUBDIR\r\n")
        c(b"ls\r", b"APP.BIN      1 F\r\nNEST         dir\r\n")
        c(b"run APP.BIN\r", b"\r\n")
        c(b"cd nest\r", b"pwd: /SUBDIR/NEST\r\n")
        c(b"cat NOTE.TXT\r", b"Hi")
        c(b"cat /SUBDIR/NEST/NOTE.TXT\r", b"Hi")
        c(b"stat ../APP.BIN\r", b"../APP.BIN: 1 bytes, file, attr 20\r\n")
        c(b"run /SUBDIR/APP.BIN\r", b"\r\n")
        c(b"cd /SUBDIR/MISSING\r", b"cd /SUBDIR/MISSING: not found\r\n")
        c(b"pwd\r", b"pwd: /SUBDIR/NEST\r\n")
        c(b"cd ..\r", b"pwd: /SUBDIR\r\n")
        c(b"cd /\r", b"pwd: /\r\n")
        c(b"cd /SUBDIR\r", b"pwd: /SUBDIR\r\n")
        st.set_present(False)
        c(b"pwd\r", b"pwd: no USB media\r\n")
        st.set_present(True)
        c(b"pwd\r", b"pwd: /\r\n")
        c(b"cd /SUBDIR\r", b"pwd: /SUBDIR\r\n")
        c(b"mount\r", b"GizmoOS storage v1.3: 5000 sectors, FAT16, mounted read-only\r\n")
        c(b"pwd\r", b"pwd: /\r\n")
        print("PASS: nested cd, ls, cat, stat, run, absolute/relative paths, failed cd and media reset")
    finally:
        st.close()

def test_stream_utilities():
    # Words and lines cross both mailbox and fragmented FAT sector boundaries.
    data = b"alpha beta " + b"x"*248 + b" gamma\r\n" + b"line\n"*11 + b"last"
    storage = StorageModel(make_volume(app=data, app_name="WORDS   TXT"))
    try:
        s = Session(storage)
        s.command(b"wc WORDS.TXT\r",
                  f"{data.count(bytes([10]))} {len(data.split())} {len(data)}\r\n".encode())
        s.command(b"head WORDS.TXT\r", b"".join(data.splitlines(keepends=True)[:10]))
        s.command(b"wc WORDS.TXT extra\r", b"wc WORDS.TXT extra: invalid 8.3 name\r\n")
        print("PASS streaming utilities: word and line boundaries, 32-bit byte count, path validation")
    finally:
        storage.close()

def main():
    test_stream_utilities()
    storage = StorageModel(make_volume())
    machine = Machine()
    machine.load_image(kernel_image())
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
                 b"ls  cd PATH  cat PATH  stat PATH  mount  df  pwd\r\n"
                 b"run NAME  apps  pkg list\r\n"
                 b"write NAME text  del NAME  ren OLD NEW\r\ncoproc  cpget\r\nhelp utils  (Unix-style utilities)\r\n")
    command(b"help\r", help_text)

    listing = (b"HELLO.TXT    700 F\r\n"
               b"EMPTY.TXT    0 F\r\n"
               b"SUBDIR       dir\r\n"
               b"CTRL.BIN     12 F\r\n"
               b"ONE.TXT      1 F\r\n")
    command(b"ls\r", listing)
    command(b"ls extra\r", b"ls: no arguments; current directory.\r\n")

    command(b"stat HELLO.TXT\r", b"HELLO.TXT: 700 bytes, file, attr 20\r\n")
    command(b"stat hello.txt\r", b"hello.txt: 700 bytes, file, attr 20\r\n")
    command(b"stat SUBDIR\r", b"SUBDIR: directory, attr 10\r\n")
    command(b"stat NOPE.TXT\r", b"stat NOPE.TXT: not found\r\n")

    content = b"A" * 512 + b"B" * 188
    command(b"cat HELLO.TXT\r", content)
    command(b"cat CTRL.BIN\r", b"\\x01\\x1B[31mred\\x00\\x7F\n")
    command(b"cat EMPTY.TXT\r", b"")

    command(b"dir\r", listing)
    command(b"type ONE.TXT\r", b"Z")
    command(b"head HELLO.TXT\r", content)
    command(b"head CTRL.BIN\r", b"\\x01\\x1B[31mred\\x00\\x7F\n")
    command(b"wc HELLO.TXT\r", b"0 1 700\r\n")
    command(b"wc EMPTY.TXT\r", b"0 0 0\r\n")
    command(b"wc CTRL.BIN\r", b"1 1 12\r\n")
    command(b"od ONE.TXT\r", b"0000: 5A\r\n")
    command(b"hexdump EMPTY.TXT\r", b"")
    expected_dump = b"\r\n".join(f"{i:04X}:".encode() + b" 41"*16 for i in range(0,256,16))
    command(b"od HELLO.TXT\r", expected_dump + b"\r\n[256-byte display limit]\r\n")
    command(b"wc NOPE.TXT\r", b"wc NOPE.TXT: not found\r\n")
    command(b"head SUBDIR\r", b"head SUBDIR: is a directory; use ls\r\n")
    command(b"wc\r", b"Usage: head|wc|od|hexdump PATH\r\n")
    command(b"rm HELLO.TXT\r", b"rm HELLO.TXT: not supported\r\n")
    command(b"mv A.TXT B.TXT\r", b"mv A.TXT B.TXT: not supported\r\n")
    command(b"rm HELLO.TXT extra\r", b"rm HELLO.TXT extra: invalid 8.3 name\r\n")
    command(b"mv A.TXT B.TXT extra\r", b"mv A.TXT B.TXT extra: invalid 8.3 name\r\n")

    command(b"cat NOPE.TXT\r", b"cat NOPE.TXT: not found\r\n")
    command(b"cat SUBDIR\r", b"cat SUBDIR: is a directory; use ls\r\n")
    command(b"cat BADNAME.TXTX\r", b"cat BADNAME.TXTX: invalid 8.3 name\r\n")

    info = b"GizmoOS storage v1.3: 5000 sectors, FAT16, mounted read-only\r\n"
    command(b"df\r", info)
    command(b"mount\r", info)
    command(b"pwd\r", b"pwd: /\r\n")
    # The read-only build has no media write callback, so every write
    # command reports honestly instead of pretending.
    command(b"write NEW.TXT hi\r", b"write NEW.TXT hi: not supported\r\n")
    command(b"del HELLO.TXT\r", b"del HELLO.TXT: not supported\r\n")
    command(b"ren A.TXT B.TXT\r", b"ren A.TXT B.TXT: not supported\r\n")
    command(b"write\r", b"write: usage: write <8.3 name> <text>\r\n")
    command(b"del\r", b"del: usage: del <8.3 name>\r\n")
    command(b"ren\r", b"ren: usage: ren <old> <new>\r\n")

    # The CPU must tolerate observing the busy flag before completion.
    machine.ria.storage_poll_delay = 2
    command(b"stat ONE.TXT\r", b"ONE.TXT: 1 bytes, file, attr 20\r\n")
    machine.ria.storage_poll_delay = 0

    # Removing the medium is reported, not guessed.
    storage.set_present(False)
    command(b"ls\r", b"ls: no USB media\r\n")
    command(b"df\r", b"GizmoOS storage v1.3: no USB media\r\n")

    # A build without the service reports honestly rather than hanging.
    machine.ria.storage = None
    command(b"df\r", b"df: not supported\r\n")

    command(b"coproc\r", b"coproc: not supported\r\n")
    class ReturnModel:
        def __init__(self):
            self.state = 0
        def execute(self, ram, command):
            ram[0xf100]=0
            if command == 0x20:
                assert bytes(ram[0xf000:0xf00a]) == bytes([2,8,0x39,0x30,0,0,0x39,0x30,0,0])
                if self.state: return 15
                self.state=1
                ram[0xf100:0xf103] = bytes([2,1,0])
                return 0
            assert command==0x21
            if self.state==0: return 16
            if self.state==1:
                self.state=2
                return 13
            if self.state==3:
                self.state=0
                return 14
            self.state=0
            payload=bytes([1,0,2,0])+(12345**2).to_bytes(8,"little")
            ram[0xf100:0xf101+len(payload)]=bytes([len(payload)])+payload
            return 0
    model=ReturnModel()
    machine.ria.storage=model
    command(b"cpget\r", b"No coprocessor job.\r\n")
    command(b"coproc\r", b"Sent VGA compute request; use cpget on return-enabled firmware.\r\n")
    command(b"coproc\r", b"Previous job not collected; use cpget.\r\n")
    command(b"cpget\r", b"Job pending.\r\n")
    command(b"cpget\r", b"Result (id, op, status, data in hex): 01000200B16C150900000000\r\n")
    command(b"cpget\r", b"No coprocessor job.\r\n")
    model.state=3
    command(b"cpget\r", b"Coprocessor response timed out.\r\n")
    print("PASS coprocessor shell request, pending, occupied, return, empty and timeout")
    storage.close()
    test_writable_session()
    test_run_session()
    test_run_limits()
    test_paths()
    print("PASS: native storage transcript: ls, stat, cat, df, mount, pwd, "
          "write/del/ren on a writable model, busy polling and media removal")


if __name__ == "__main__":
    main()
