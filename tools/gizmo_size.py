#!/usr/bin/env python3
"""Measure and check the Gizmo OS native resource budget.

Reads an LLVM-MOS ELF (via llvm-size -A) and the packaged .rp6502 ROM, then
reports the executable packaging size separately from the actual RP6502
memory consumption.  With --check it exits non-zero when a documented budget
is exceeded, so the CMake build can fail on regressions.

Budgets are the Phase 07 baseline plus headroom; see docs/ARCHITECTURE.md.
"""

import argparse
import os
import re
import subprocess
import sys

# RP6502 memory model, from the llvm-mos RP6502 linker script:
#   ram : ORIGIN = 0x0200, LENGTH = 0xfd00   (0x0200..0xff00)
#   __stack = 0xff00 (soft stack grows down)
RAM_ORIGIN = 0x0200
STACK_BOTTOM = 0xFF00
STACK_RESERVE = 0x400  # llvm-mos default __stack_reserve_size

# Documented Phase 07 budgets (Release built with -Os, per the LLVM-MOS SDK
# recommendation of size optimization for MOS targets). The RP6502 links a
# program into $0200-$FF00 (about 63 KiB), so 28 KiB of loaded image plus
# 2 KiB BSS and 32 KiB of free RAM fits with headroom.
BUDGETS = {
    "image": 28 * 1024,   # text + rodata + data (loaded bytes)
    "free_ram": 32 * 1024,  # RAM left between bss end and the stack
    "bss": 2 * 1024,
    "zp": 224,             # hard limit of the zero-page region
}

SECTION_RE = re.compile(r"^\.(\S+)\s+(\d+)\s+(\d+)\s*$")


def parse_llvm_size(llvm_size, elf):
    proc = subprocess.run(
        [llvm_size, "-A", elf], capture_output=True, text=True, check=True
    )
    sections = {}
    for line in proc.stdout.splitlines():
        match = SECTION_RE.match(line)
        if match:
            sections[match.group(1)] = (int(match.group(2)), int(match.group(3)))
    if not sections:
        raise SystemExit(f"{llvm_size} -A produced no sections for {elf}")
    return sections


def measure(sections, rom_size):
    image = sum(
        sections[name][0] for name in ("text", "rodata", "data") if name in sections
    )
    bss = sum(
        sections[name][0] for name in ("bss", "noinit") if name in sections
    )
    zp = sum(sections[name][0] for name in sections if name.startswith("zp"))

    alloc = [(addr, size) for name, (size, addr) in sections.items()
             if not name.startswith("zp") and addr >= RAM_ORIGIN]
    max_end = max(addr + size for addr, size in alloc) if alloc else RAM_ORIGIN
    free_ram = STACK_BOTTOM - max_end

    return {
        "rom": rom_size,
        "image": image,
        "bss": bss,
        "zp": zp,
        "free_ram": free_ram,
        "stack_reserve": STACK_RESERVE,
        "xram": 0,  # no XRAM sections are linked yet
    }


def report(metrics):
    print("Gizmo OS resource baseline")
    print(f"  Packaged ROM:   {metrics['rom']:6d} bytes "
          f"({metrics['rom'] / 1024:6.1f} KiB)   distribution size (.rp6502)")
    print(f"  RAM image:      {metrics['image']:6d} bytes "
          f"({metrics['image'] / 1024:6.1f} KiB)   loaded code + const + data")
    print(f"  BSS:            {metrics['bss']:6d} bytes   zero-initialized data")
    print(f"  Zero page:      {metrics['zp']:6d} bytes   (of {BUDGETS['zp']})")
    print(f"  Stack reserve:  {metrics['stack_reserve']:6d} bytes   grows down from "
          f"0x{STACK_BOTTOM:04X}")
    print(f"  Free RAM:       {metrics['free_ram']:6d} bytes "
          f"({metrics['free_ram'] / 1024:6.1f} KiB)   heap and stack growth")
    print(f"  XRAM:           {metrics['xram']:6d} bytes   not yet used")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("elf", help="linked ELF from the llvm-mos build")
    parser.add_argument("rom", help="packaged .rp6502 ROM")
    parser.add_argument("--llvm-size", required=True,
                        help="path to llvm-size from the LLVM-MOS SDK")
    parser.add_argument("--check", action="store_true",
                        help="exit non-zero when a budget is exceeded")
    args = parser.parse_args()

    if not os.path.exists(args.elf):
        raise SystemExit(f"ELF not found: {args.elf}")
    if not os.path.exists(args.rom):
        raise SystemExit(f"ROM not found: {args.rom}")

    sections = parse_llvm_size(args.llvm_size, args.elf)
    metrics = measure(sections, os.path.getsize(args.rom))
    report(metrics)

    failures = []
    if metrics["image"] > BUDGETS["image"]:
        failures.append(f"RAM image {metrics['image']} > {BUDGETS['image']}")
    if metrics["free_ram"] < BUDGETS["free_ram"]:
        failures.append(f"free RAM {metrics['free_ram']} < {BUDGETS['free_ram']}")
    if metrics["bss"] > BUDGETS["bss"]:
        failures.append(f"BSS {metrics['bss']} > {BUDGETS['bss']}")
    if metrics["zp"] > BUDGETS["zp"]:
        failures.append(f"zero page {metrics['zp']} > {BUDGETS['zp']}")

    if failures and args.check:
        for failure in failures:
            print(f"Budget exceeded: {failure}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
