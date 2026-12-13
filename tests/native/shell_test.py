#!/usr/bin/env python3
"""Native emulator regression test for the Gizmo OS shell.

Runs the packaged ROM in the official RP6502 emulator (headless) and drives
the shell over the machine console.  Covers the command registry, quoted
paths, drive prefixes, line endings, oversized and invalid input, terminal
escape-injection prevention, bounded text viewing and storage errors.  The
RP6502_EMU environment variable and --save-file are provided by the
rp6502_test() harness.
"""

import argparse
import os
import re
import subprocess
import tempfile

LONG_PATH = "/no-such-dir-" + ("x" * 50)

COMPREHENSIVE = (
    "help \r\n"
    "version\n"
    "about\r"
    "sysinfo\n"
    "pwd\n"
    "ls\n"
    "ls sample\n"
    "ls empty\n"
    "ls FS:\n"
    "ls /no-such-gizmo-directory\n"
    "ls " + LONG_PATH + "\n"
    "cd /no-such-gizmo-directory\n"
    "stat missing.txt\n"
    "stat fixture.txt\n"
    "stat sample\n"
    "stat " + LONG_PATH + "\n"
    "cat fixture.txt\n"
    "cat missing.txt\n"
    "cat bin.dat\n"
    "cat big.txt\n"
    "cat \"space name.txt\"\n"
    "df\n"
    "df FS:\n"
    "mkdir emudir\n"
    "mkdir emudir\n"
    "copy fixture.txt copy.txt\n"
    "copy fixture.txt copy.txt\n"
    "cat copy.txt\n"
    "rename copy.txt renamed.txt\n"
    "rename renamed.txt fixture.txt\n"
    "rm missing.txt\n"
    "y\n"
    "rm renamed.txt\n"
    "n\n"
    "rm renamed.txt\n"
    "y\n"
    "uptime\n"
    "date\n"
    "xram\n"
    "cat a b\n"
    "unknown\n"
    "   \t \n"
    "  ls  \n"
    + ("0" * 90) + "\n"
    "exit\n"
)


def run(emu, rom, save_file, feed, cwd):
    return subprocess.run(
        [emu, rom, "--headless", "--phi2", "0", "--save-file", save_file],
        input=feed,
        capture_output=True,
        text=True,
        cwd=cwd,
    )


def expect(name, cond):
    if not cond:
        raise SystemExit(f"FAIL: {name}")


def make_fixture(root):
    with open(os.path.join(root, "fixture.txt"), "w") as handle:
        handle.write("synthetic test data\n")
    with open(os.path.join(root, "space name.txt"), "w") as handle:
        handle.write("quoted path\n")
    with open(os.path.join(root, "bin.dat"), "wb") as handle:
        handle.write(b"binary\x01\x1b[31mred\x00end")
    with open(os.path.join(root, "big.txt"), "w") as handle:
        handle.write("A" * 5000)
    os.mkdir(os.path.join(root, "sample"))
    os.mkdir(os.path.join(root, "empty"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--save-file", required=True,
                        help="image behind the emulator SAVE: drive")
    parser.add_argument("rom", help="packaged .rp6502 ROM")
    args = parser.parse_args()

    emu = os.environ.get("RP6502_EMU")
    if not emu:
        raise SystemExit("RP6502_EMU is not set")

    with tempfile.TemporaryDirectory() as fixture:
        make_fixture(fixture)

        proc = run(emu, args.rom, args.save_file, COMPREHENSIVE, fixture)
        expect("comprehensive run exits cleanly", proc.returncode == 0)
        out = proc.stdout

        for text in (
            "Show commands",
            "Gizmo OS 0.1.0-dev",
            "native RP6502 shell",
            "Platform: RP6502 / 65C02",
            "CPU clock: 8000 kHz",
        ):
            expect(f"output contains {text!r}", text in out)

        # Directory listing: entries, directory flag and read-only errors.
        expect("ls lists fixture.txt", "fixture.txt" in out)
        expect("ls lists sample as directory", "[DIR] sample" in out)
        expect("ls empty directory succeeds", "ls: empty:" not in out)
        expect("ls reports missing directory",
               "ls: /no-such-gizmo-directory: not found" in out)
        expect("ls rejects a long path gracefully",
               "ls: " + LONG_PATH + ": not found" in out)

        # cd and stat paths, including missing files.
        expect("cd reports missing directory",
               "cd: /no-such-gizmo-directory: not found" in out)
        expect("stat reports missing file",
               "stat: missing.txt: not found" in out)
        expect("stat rejects a long path gracefully",
               "stat: " + LONG_PATH + ": not found" in out)
        expect("stat reports file size", "20 bytes  file" in out)
        expect("stat reports directory", "0 bytes  directory" in out)

        # cat: content, missing file, quoted path and drive prefixes.
        expect("cat shows file content",
               "synthetic test data\\x0A" in out)
        expect("cat reports missing file",
               "cat: missing.txt: not found" in out)
        expect("cat reads quoted path", "quoted path\\x0A" in out)
        expect("df reports free space", "KiB free of" in out)

        # Safe file management: mkdir, copy, rename and confirmed rm.
        expect("mkdir creates a directory", "mkdir: emudir created" in out)
        expect("mkdir reports collision", "mkdir: emudir: already exists" in out)
        expect("copy copies without overwrite",
               "copy: fixture.txt -> copy.txt: copied" in out)
        expect("copy refuses overwrite", "copy: copy.txt: already exists" in out)
        expect("rename renames without overwrite",
               "rename: copy.txt -> renamed.txt: renamed" in out)
        expect("rename refuses overwrite",
               "rename: fixture.txt: already exists" in out)
        expect("rm reports missing file", "rm: missing.txt: not found" in out)
        expect("rm cancels on non-confirmation", "cancelled" in out)
        expect("rm deletes after confirmation", "rm: renamed.txt deleted" in out)

        # Bounded viewing truncates oversized files.
        expect("cat truncates oversized file",
               "cat: output truncated at 4096 bytes" in out)

        # Terminal escape injection is neutralized: the ANSI escape byte
        # 0x1B is printed as a \x1B sequence, not passed through raw.
        expect("binary control bytes are escaped", "\\x01\\x1B[31mred\\x00end" in out)
        expect("raw ESC byte is never emitted", "\x1b[" not in out)

        # sysinfo distinguishes observed readings from specifications.
        expect("sysinfo reports code page", "Code page:" in out)
        expect("sysinfo reports terminal size", "Terminal:" in out)
        expect("sysinfo labels the memory spec", "64 KiB XRAM (specified)" in out)

        # uptime, date and the XRAM allocation map.
        expect("uptime reports runtime", "uptime:" in out)
        expect("date prints an ISO-style timestamp",
               re.search(r"\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}", out) is not None)
        expect("xram prints the allocation map", "XRAM allocation map" in out)

        # Argument validation and input edge cases.
        expect("too many arguments rejected", "cat: usage: cat <path>" in out)
        expect("single unknown-command message",
               out.count("Unknown command") == 1)
        expect("single too-long message", out.count("Command too long") == 1)

        # EOF without a trailing newline still runs the final line.
        proc = run(emu, args.rom, args.save_file, "version", fixture)
        expect("EOF run exits cleanly", proc.returncode == 0)
        expect("EOF run ran the final line",
               "Gizmo OS 0.1.0-dev" in proc.stdout)

        # clear emits the documented VT100 clear-and-home sequence.
        proc = run(emu, args.rom, args.save_file, "clear\nexit\n", fixture)
        expect("clear run exits cleanly", proc.returncode == 0)
        expect("clear emits the VT100 sequence",
               "\x1b[2J\x1b[H" in proc.stdout)

        # The menu renders, j navigates, enter selects, and q returns.
        proc = run(emu, args.rom, args.save_file, "menu\nj\nxq\nexit\n", fixture)
        expect("menu run exits cleanly", proc.returncode == 0)
        expect("menu draws the title", "Contemporary Classic" in proc.stdout)
        expect("menu j key moves focus", "\x1b[7mList files" in proc.stdout)
        expect("menu enter runs the list action",
               "fixture.txt" in proc.stdout)

        # The file browser renders and quits.
        proc = run(emu, args.rom, args.save_file, "browser\nq\nexit\n", fixture)
        expect("browser run exits cleanly", proc.returncode == 0)
        expect("browser draws the header", "Gizmo OS - Files" in proc.stdout)
        expect("browser lists entries", "fixture.txt" in proc.stdout)
        expect("browser shows the status bar", "enter open" in proc.stdout)

        # PSG tone and VGA canvas selection.
        proc = run(emu, args.rom, args.save_file,
                   "beep\nbeep off\nvideo\nvideo 0\nvideo 9\nexit\n", fixture)
        expect("beep/video run exits cleanly", proc.returncode == 0)
        expect("beep sounds", "PSG channel 0" in proc.stdout)
        expect("beep stops", "beep: off" in proc.stdout)
        expect("video selects canvas", "canvas 320x240" in proc.stdout)
        expect("video restores console", "canvas console" in proc.stdout)
        expect("video rejects unknown canvas", "unknown canvas 9" in proc.stdout)

    print("Native shell emulator test passed")


if __name__ == "__main__":
    main()
