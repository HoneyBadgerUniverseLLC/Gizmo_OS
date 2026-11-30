#!/usr/bin/env python3
"""Scripted emulator screenshots for the Gizmo OS interface.

Renders the menu and the file browser to PNG screenshots through the
official RP6502 emulator's script channel, and proves menu selection by
choosing the list action with a number key.  The console input is line
buffered in script mode, so single-key j/k navigation is exercised in the
headless shell test instead.  The RP6502_EMU environment variable is
provided by the rp6502_test() harness; the ROM is a positional argument.
"""

import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))

import rp6502  # noqa: E402


def check_png(name):
    with open(name, "rb") as handle:
        magic = handle.read(8)
    if magic != b"\x89PNG\r\n\x1a\n":
        raise SystemExit(f"FAIL: {name} is not a valid PNG")
    if os.path.getsize(name) < 100:
        raise SystemExit(f"FAIL: {name} is too small to be a rendered frame")


def main():
    # The harness runs the test in its own build directory, which is also
    # the emulator's FS: drive. Provide a fixture so the menu's list action
    # has a known file to print.
    with open("f.txt", "w") as handle:
        handle.write("interface fixture\n")

    emu = rp6502.Emu()
    try:
        # Boot into the shell, then open the menu and render it.
        emu.cmd('wait stdout "gizmo>"')
        emu.cmd('type "menu\\r"')
        emu.cmd('wait stdout "Contemporary Classic"')
        emu.cmd('wait stdout "enter select"')
        emu.cmd('shot "menu.png"')

        # Select the list action with the number key and wait for its output.
        emu.cmd('type "2\\r"')
        emu.cmd('wait stdout "f.txt"')
        emu.cmd('type "q\\r"')
        emu.cmd('wait stdout "gizmo>"')

        # Open the file browser and render it.
        emu.cmd('type "browser\\r"')
        emu.cmd('wait stdout "Gizmo OS - Files"')
        emu.cmd('wait stdout "enter open"')
        emu.cmd('shot "browser.png"')
        emu.cmd('type "q\\r"')
        emu.cmd('wait stdout "gizmo>"')

        # Leave the shell cleanly so the emulator exits with the program's
        # exit code.
        emu.cmd('type "exit\\r"')
    finally:
        emu.close()

    for name in ("menu.png", "browser.png"):
        check_png(name)
    print("Interface test passed")


if __name__ == "__main__":
    main()
