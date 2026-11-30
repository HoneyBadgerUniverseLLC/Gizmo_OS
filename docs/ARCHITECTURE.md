# Architecture
Gizmo OS is a native 65C02 application environment. The stock RIA and VGA firmware remain untouched. Use documented RP6502 APIs rather than inventing hardware registers. Keep the shell, platform adapters and applications separate as they grow.

## Boundaries
- Native core: bounded buffers, explicit resource budgets, no host assumptions.
- RIA adapter: file, input, sound and system services, introduced incrementally.
- VGA adapter: text first; graphics only after verified API and hardware tests.
- Host tools: optional, independent; HB Link may gain an RP6502 adapter later.
- Storage: no writes in initial shell; future formats documented and exportable.
- Interface: Contemporary Classic where appropriate; readable text and keyboard-first navigation.

## Resource budget
The RP6502 links a 64 KiB RAM image into the address range $0200-$FF00; the
soft stack starts at $FF00 and grows down. Packaged ROM size is a
distribution figure only and is not the program's RAM consumption.

Measured Phase 01 baseline (Release, LLVM-MOS v23.4.0, see tools/gizmo_size.py):

| Resource | Baseline | Budget |
| --- | --- | --- |
| Packaged ROM (.rp6502) | 52679 B | reported only |
| RAM image (text+rodata+data) | 51316 B | <= 55 KiB |
| BSS (zero-init + noinit) | 782 B | <= 2 KiB |
| Zero page | 198 B | <= 224 B (hard limit) |
| Stack reserve | 1024 B | fixed by linker |
| Free RAM (heap + stack) | 12486 B | >= 8 KiB |
| XRAM | 0 B | unused so far |

The budget check fails the native build when the RAM image, BSS or zero
page grow past budget, or free RAM falls below budget. Re-measure with
`sh tests/budget.sh` and update this table when the baseline changes.

## Hardware identity
Physical Gizmo is identified by exact USB descriptors — vendor ID 0x2E8A,
product ID 0x4001 and serial 278C67AA194403C6 — resolved at runtime by
tools/gizmo_hw.py. The tool never auto-selects a serial port and refuses an
ambiguous or missing match. The separate PicoCalc adapter (1A86:7523) is
listed but never accessed.
