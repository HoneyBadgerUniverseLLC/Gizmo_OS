#!/usr/bin/env python3
"""Application model test for Gizmo OS.

Boots the sample C and assembly ROMs directly, and runs the C application
from the shell with the `run` command.  The RP6502_EMU environment variable
is provided by the rp6502_test() harness; the ROMs are positional arguments
(gizmo, hello_c, hello_asm).
"""

import argparse
import os
import shutil
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))

import rp6502  # noqa: E402


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("roms", nargs="+",
                        help="gizmo, hello_c and hello_asm ROMs, in order")
    args = rp6502.parse_args(parser)
    if len(args.roms) < 3:
        raise SystemExit("expected three ROMs: gizmo, hello_c, hello_asm")
    gizmo, hello_c, hello_asm = args.roms[0], args.roms[1], args.roms[2]

    # The emulator's FS: drive is the working directory, so put a copy of the
    # C application where the shell can reach it by name.
    shutil.copy(hello_c, "hello.rp6502")

    # Run the C application from the shell; it replaces the shell.
    emu = rp6502.Emu(gizmo)
    try:
        emu.cmd('wait stdout "gizmo>"')
        emu.cmd('type "run FS:hello.rp6502\\r"')
        emu.cmd('wait stdout "Hello from a Gizmo application"')
    finally:
        emu.close()

    # Boot the C application directly and check argv[0] is passed.
    emu = rp6502.Emu(hello_c)
    try:
        emu.cmd('wait stdout "Hello from a Gizmo application"')
        emu.cmd('wait stdout "argc=1"')
        emu.cmd('wait stdout "argv[0]="')
    finally:
        emu.close()

    # Boot the assembly application directly.
    emu = rp6502.Emu(hello_asm)
    try:
        emu.cmd('wait stdout "HI"')
    finally:
        emu.close()

    print("Applications test passed")


if __name__ == "__main__":
    main()
