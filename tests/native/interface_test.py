#!/usr/bin/env python3
"""Scripted emulator navigation, graphics and audio checks for Gizmo OS.

Drives the packaged ROM through the official RP6502 emulator's script
channel: the menu and file browser are rendered to PNG screenshots, a VGA
canvas switch is verified by comparing frame CRCs, and a PSG beep is
verified by recording non-silent audio.  The RP6502_EMU environment
variable is provided by the rp6502_test() harness; the ROM is a positional
argument.
"""

import os
import struct
import sys
import wave

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))

import rp6502  # noqa: E402


def check_png(name):
    with open(name, "rb") as handle:
        magic = handle.read(8)
    if magic != b"\x89PNG\r\n\x1a\n":
        raise SystemExit(f"FAIL: {name} is not a valid PNG")
    if os.path.getsize(name) < 100:
        raise SystemExit(f"FAIL: {name} is too small to be a rendered frame")


def check_beep(name):
    with wave.open(name, "rb") as audio:
        frames = audio.readframes(audio.getnframes())
        width = audio.getsampwidth()
        channels = audio.getnchannels()
    count = len(frames) // (width * channels)
    samples = struct.unpack("<%dh" % (count * channels), frames)
    if not samples or max(abs(sample) for sample in samples) < 1000:
        raise SystemExit("FAIL: beep.wav is silent")


def main():
    # The harness runs the test in its own build directory, which is also
    # the emulator's FS: drive. Provide a fixture so the menu's list action
    # has a known file to print.
    with open("f.txt", "w") as handle:
        handle.write("interface fixture\n")

    crc_canvas = ""
    crc_console = ""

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

        # Switch to the 320x240 canvas and back, comparing the frame CRC to
        # prove the canvas changed and the console was restored.
        emu.cmd('type "video\\r"')
        emu.cmd('wait stdout "canvas 320x240"')
        crc_canvas = emu.cmd("crc").strip()
        emu.cmd('type "video 0\\r"')
        emu.cmd('wait stdout "canvas console"')
        crc_console = emu.cmd("crc").strip()

        # Sound a PSG tone and record it.
        emu.cmd('type "beep\\r"')
        emu.cmd('wait stdout "PSG channel 0"')
        emu.cmd('wav "beep.wav" 300')
        emu.cmd('type "beep off\\r"')
        emu.cmd('wait stdout "beep: off"')

        # Leave the shell cleanly so the emulator exits with the program's
        # exit code.
        emu.cmd('type "exit\\r"')
    finally:
        emu.close()

    for name in ("menu.png", "browser.png"):
        check_png(name)
    if not crc_canvas or not crc_console or crc_canvas == crc_console:
        raise SystemExit("FAIL: canvas switch did not change the frame")
    check_beep("beep.wav")
    print("Interface test passed")


if __name__ == "__main__":
    main()
