#!/usr/bin/env python3
"""Gated flash helper for GizmoOS firmware candidates.

This tool exists to make a physical trial deliberate. By default it only
inspects: it verifies the candidate hash, the recovery images and the USB
topology, then prints what it would do. It writes nothing without an
explicit `--authorize <sha256>` that matches the exact file you name.

Safety rules enforced here:
  * one, and only one, Raspberry Pi BOOTSEL device must be present;
  * the candidate file's SHA-256 must equal the string passed to
    --authorize, so a rebuilt or stale image cannot be flashed by accident;
  * the known-good keyboard image must exist for recovery;
  * the CH340 adapter is never a target and blocks nothing, but its
    presence is reported because it must never be used for Gizmo.

There is no automatic mode, no "latest file" lookup and no device guessing.
See docs/STORAGE.md and docs/DIRECT-CONNECT.md for the trial procedures.

Usage:
    python3 tools/flash_candidate.py --candidate build/.../gizmo_ria.uf2
    python3 tools/flash_candidate.py --candidate ... --authorize <sha256>
"""

import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys

RECOVERY_DIR = os.path.expanduser("~/Gizmo-recovery")
RECOVERY_KEYBOARD = "gizmo-ria-f99b6b9-standalone-pass.uf2"
CH340 = (0x1A86, 0x7523)
BOOTSEL_PIDS = {0x0003, 0x000F}  # RP2040 / RP2350 bootloader


def sha256(path):
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def usb_devices():
    """Read the USB tree without opening any device node."""
    try:
        out = subprocess.run(
            ["ioreg", "-p", "IOUSB", "-w0", "-l"],
            capture_output=True, text=True, check=True).stdout
    except (OSError, subprocess.CalledProcessError):
        return []
    devices = []
    vendor = product = serial = None
    for line in out.splitlines():
        m = re.search(r'"idVendor"\s*=\s*(\d+)', line)
        if m:
            vendor = int(m.group(1))
            product = serial = None
            continue
        m = re.search(r'"idProduct"\s*=\s*(\d+)', line)
        if m and vendor is not None:
            product = int(m.group(1))
            continue
        m = re.search(r'"USB Serial Number"\s*=\s*"([^"]*)"', line)
        if m and product is not None:
            serial = m.group(1)
            devices.append((vendor, product, serial))
            vendor = product = serial = None
    if vendor is not None and product is not None:
        devices.append((vendor, product, serial))
    return devices


def picotool_probe():
    """Ask picotool what is in bootloader mode.

    Returns (state, detail) where state is "one", "none" or "ambiguous".
    picotool succeeds with exactly one device and refuses when several are
    attached, which is the check that matters before a write.
    """
    exe = shutil.which("picotool")
    if not exe:
        return "ambiguous", "picotool not found on PATH"
    proc = subprocess.run([exe, "info"], capture_output=True, text=True)
    text = (proc.stdout or "") + (proc.stderr or "")
    if proc.returncode == 0:
        return "one", proc.stdout
    if "No accessible" in text:
        return "none", text.strip().splitlines()[0]
    return "ambiguous", text.strip().splitlines()[0] if text.strip() else "picotool error"


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--candidate", required=True,
                        help="UF2 file to consider")
    parser.add_argument("--authorize", metavar="SHA256",
                        help="exact candidate SHA-256; required to write anything")
    args = parser.parse_args()

    problems, notes = [], []

    if not os.path.isfile(args.candidate):
        print(f"FAIL: {args.candidate} does not exist")
        return 1
    digest = sha256(args.candidate)
    print(f"candidate : {args.candidate}")
    print(f"sha256    : {digest}")
    print(f"size      : {os.path.getsize(args.candidate)} bytes")

    recovery = os.path.join(RECOVERY_DIR, RECOVERY_KEYBOARD)
    if os.path.isfile(recovery):
        print(f"recovery  : {recovery} (sha256 {sha256(recovery)[:16]}…)")
    else:
        problems.append(f"known-good keyboard image missing: {recovery}")

    devices = usb_devices()
    ch340 = [d for d in devices if (d[0], d[1]) == CH340]
    bootsel = [d for d in devices if d[0] == 0x2E8A and d[1] in BOOTSEL_PIDS]
    # The bootloader presents as mass storage, which the IOUSB tree can hide,
    # so picotool is the authoritative detector for the write target.
    boot_state, boot_detail = picotool_probe()
    consoles = [d for d in devices if d[0] == 0x2E8A and d[1] == 0x4001]
    for vendor, product, serial in consoles:
        if serial != "278C67AA194403C6":
            problems.append(
                f"an RP6502 console with unexpected serial is attached: {serial}")
        else:
            notes.append("RP6502 console present (serial 278C67AA194403C6)")
    if ch340:
        notes.append("CH340 adapter present — never a Gizmo target")
    if boot_state == "one":
        notes.append("one BOOTSEL device present (picotool)")
        for line in boot_detail.splitlines():
            if any(k in line for k in ("name:", "chip:", "image type:")):
                notes.append(f"picotool {line.strip()}")
    elif boot_state == "none":
        notes.append(f"no BOOTSEL device present (picotool: {boot_detail})")
    else:
        problems.append(f"bootloader state is ambiguous: {boot_detail}")
    if len(bootsel) > 1:
        problems.append(f"{len(bootsel)} BOOTSEL devices in the USB tree; expected one")

    for note in notes:
        print(f"note      : {note}")
    for problem in problems:
        print(f"BLOCKED   : {problem}")

    if not args.authorize:
        print()
        print("Dry run. Nothing was written.")
        print("To flash, re-run with --authorize", digest)
        return 2 if problems else 0

    if args.authorize.strip().lower() != digest:
        print()
        print("FAIL: --authorize does not match this file's SHA-256. Nothing written.")
        return 1
    if problems:
        print()
        print("FAIL: prerequisites are not met. Nothing written.")
        return 1
    if boot_state != "one":
        print()
        print("FAIL: need exactly one BOOTSEL device. Nothing written.")
        return 1

    exe = shutil.which("picotool")
    print()
    print("Authorized. Writing with verification and staying in BOOTSEL (-x not used).")
    write = subprocess.run([exe, "load", "-v", args.candidate])
    if write.returncode != 0:
        print("FAIL: picotool load failed")
        return 1
    verify = subprocess.run([exe, "verify", args.candidate])
    if verify.returncode != 0:
        print("FAIL: picotool verify failed — recover with the known-good image")
        return 1
    print("Done and verified. Disconnect the Mac data cable before powering the machine.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
