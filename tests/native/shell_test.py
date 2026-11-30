#!/usr/bin/env python3
"""Native emulator regression test for the Gizmo OS shell.

Runs the packaged ROM in the official RP6502 emulator (headless) and drives
the shell over the machine console, covering line endings (LF, CR, CRLF),
blank and whitespace-padded input, oversized commands, storage errors and
end-of-input handling.  The RP6502_EMU environment variable and --save-dir
are provided by the rp6502_test() harness.
"""

import argparse
import os
import subprocess
import tempfile

COMPREHENSIVE = (
    "help \r\n"
    "version\n"
    "about\r"
    "sysinfo\n"
    "pwd\n"
    "ls\n"
    "ls sample\n"
    "ls /no-such-gizmo-directory\n"
    "unknown\n"
    "   \t \n"
    "  ls  \n"
    + ("0" * 90) + "\n"
    "exit\n"
)


def run(emu, rom, save_dir, feed, cwd):
    return subprocess.run(
        [emu, rom, "--headless", "--phi2", "0", "--save-dir", save_dir],
        input=feed,
        capture_output=True,
        text=True,
        cwd=cwd,
    )


def expect(name, cond):
    if not cond:
        raise SystemExit(f"FAIL: {name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--save-dir", required=True,
                        help="folder behind the emulator SAVE: drive")
    parser.add_argument("rom", help="packaged .rp6502 ROM")
    args = parser.parse_args()

    emu = os.environ.get("RP6502_EMU")
    if not emu:
        raise SystemExit("RP6502_EMU is not set")

    with tempfile.TemporaryDirectory() as fixture:
        with open(os.path.join(fixture, "fixture.txt"), "w") as handle:
            handle.write("synthetic test data\n")
        os.mkdir(os.path.join(fixture, "sample"))

        proc = run(emu, args.rom, args.save_dir, COMPREHENSIVE, fixture)
        expect("comprehensive run exits cleanly", proc.returncode == 0)
        out = proc.stdout
        for text in (
            "Show commands",
            "Gizmo OS 0.1.0-dev",
            "native RP6502 shell",
            "Platform: RP6502 / 65C02",
            "CPU clock: 8000 kHz",
            "fixture.txt",
            "[DIR] sample",
            "ls: error",
        ):
            expect(f"output contains {text!r}", text in out)
        expect("single unknown-command message", out.count("Unknown command") == 1)
        expect("single too-long message", out.count("Command too long") == 1)

        proc = run(emu, args.rom, args.save_dir, "version", fixture)
        expect("EOF run exits cleanly", proc.returncode == 0)
        expect("EOF run ran the final line", "Gizmo OS 0.1.0-dev" in proc.stdout)

    print("Native shell emulator test passed")


if __name__ == "__main__":
    main()
