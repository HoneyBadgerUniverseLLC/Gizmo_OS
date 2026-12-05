# Architecture
GizmoOS is an independent native operating system for the RP6502. The physical 65C02 executes the GizmoOS kernel and applications. The RIA owns board-level bus, clock, reset and peripheral services; the VGA coprocessor renders the display. The final runtime must not require the stock monitor, RIA firmware, VGA firmware or stock SDK service ABI. Stock firmware is a hardware reference and recovery option. The existing SDK shell is a migration reference.

The independent system is under development. See [kernel ABI](../kernel/README.md), [firmware](../firmware/README.md) and [hardware reference](HARDWARE.md). Sections below describing stock APIs and measurements apply to the reference userland only.

## Boundaries
- Native core: bounded buffers, explicit resource budgets, no host assumptions.
- RIA adapter: file, input, sound and system services, introduced incrementally.
- VGA adapter: text first; graphics only after verified API and hardware tests.
- Host tools: optional, independent; HB Link's RP6502 adapter is tools/gizmo_link.py, read-only first.
- Storage: writes are limited to the safe file commands (mkdir, copy, rename, rm); copy and rename never overwrite, and rm asks before deleting. Formats documented and exportable.
- Interface: Contemporary Classic where appropriate; readable text and keyboard-first navigation.

## Resource budget
The RP6502 links a 64 KiB RAM image into the address range $0200-$FF00; the
soft stack starts at $FF00 and grows down. Packaged ROM size is a
distribution figure only and is not the program's RAM consumption.

The Release preset compiles with `-Os`. The LLVM-MOS SDK documentation
recommends size optimization (its default MinSizeRel build type) for MOS
targets; `-O3` inlines the stdio machinery into every call site and bloats
the image. Measured Phase 07 baseline (Release, LLVM-MOS v23.4.0, see
tools/gizmo_size.py):

| Resource | Baseline | Budget |
| --- | --- | --- |
| Packaged ROM (.rp6502) | 25943 B | reported only |
| RAM image (text+rodata+data) | 25160 B | <= 28 KiB |
| BSS (zero-init + noinit) | 1912 B | <= 2 KiB |
| Zero page | 208 B | <= 224 B (hard limit) |
| Stack reserve | 1024 B | fixed by linker |
| Free RAM (heap + stack) | 37520 B | >= 32 KiB |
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

## Shell parser and command registry
The shell keeps a small static command registry in src/shell.c: each entry
binds a name to a handler and a one-line help string, so adding a command
does not touch the dispatch loop. A two-pointer tokenizer splits the input
in place, supporting double-quoted words and backslash escapes, and caps
the argument count. The main loop in src/main.c owns bounded line input and
passes the NUL-terminated line to the registry; it never interprets input
itself.

## Terminal safety
File and directory contents are untrusted. Anything the shell prints from a
path, a listing or a file is passed through the byte sanitizer in
src/platform.c, which renders control bytes (including ESC) as \xNN. This
prevents terminal escape injection from filenames or file contents while
keeping printable ASCII readable.

## XRAM
XRAM is 64 KiB of extended RAM banked through the RIA XREG window. It is
not used yet; see [docs/XRAM.md](XRAM.md) for the proposed allocation map.
No code writes arbitrary XRAM addresses; regions are claimed by explicit,
documented name only.

## File management safety
Write commands are explicit and bounded: `mkdir` creates a directory,
`copy` duplicates a file, `rename` moves it and `rm` deletes it after a
y/N confirmation. `copy` opens its destination with O_EXCL (FatFs
FA_CREATE_NEW), so it never overwrites. `rename` refuses a destination
that already exists. Neither check is a lock, and the underlying RIA
rename is not atomic when it must remove an existing name, so overwrite
races remain possible; the shell avoids the overwriting path by default.

## Text interface
The `menu` and `browser` commands draw a Contemporary Classic interface on
the console with VT cursor, color and reverse-video sequences, using muted
light colors and ASCII-only text for code page 437. The console's readline
layer consumes escape sequences before a program reading raw stdin sees
them, so navigation uses plain keys: `j`/`k` move the focus, Enter selects,
digits select menu items, and `q` returns to the shell. The browser caps its
listing to 20 entries and truncates long names for display.

## Graphics and audio
The RP6502 exposes video and audio through the XREG space. Device 1 is
video: channel 0 index 0 selects a canvas (0 console, 1 320x240, 2 320x180,
3 640x480, 4 640x360, 5 320x200, 6 640x400) and index 1 applies a mode
program; the mode program is an eight-word scanline table with fill and
sprite configurations pointing into XRAM, and is not yet used by Gizmo.
Device 0 is the RIA's own: channel 1 index 0 maps the PSG block and index 1
maps the OPL2 block; each PSG channel is eight bytes (frequency in Hz x 3,
duty, attack volume/rate, decay, waveform/release, pan/gate). Writing inside
a mapped PSG block routes to the PSG engine. Gizmo's `beep` drives one PSG
channel and `video` selects a canvas and restores the console; both reserve
their XRAM in docs/XRAM.md. FM (OPL2) is mapped but not yet played.

## Applications
Applications are ordinary RP6502 ROMs; the shell's `run` command execs one
via `ria_execl` and the RIA replaces the running program. There is no
multitasking or dynamic loading. See [docs/APPLICATIONS.md](APPLICATIONS.md)
for the executable format, argv caveat, launcher/return-to-shell semantics
and build recipe. Applications receive argv when they provide `__argv_mem`.

## Host transport
Gizmo Link ([tools/gizmo_link.py](../tools/gizmo_link.py)) is an optional,
local-first, read-only serial companion. It verifies the device identity
through the same exact VID/PID/serial gate as gizmo_hw.py, opens the serial
port with a timeout, and sends read-only shell commands. Write operations
are reserved and refuse with a clear message; physical transfers require
separate maintainer approval. The transport is a small interface with a mock
implementation so the command logic is tested without hardware
(tests/link_test.py).
