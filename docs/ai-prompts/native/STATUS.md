# Native development handoff status

**Baseline:** 35737e4. N01 storage increment: commit `3b2f2c1`.
**Date:** 2026-12-05
**Owner gate:** no physical access, flash, reset, tags or releases.

## N01 Storage — storage ABI v1 connected

The read-only path is now end to end on the host: FAT16/FAT32 root reader →
TinyUSB MSC transport (mock-tested) → storage service v1 → native 65C02
shell. `$FFE3` queues one command; the RIA main loop runs it outside every
bus phase, bounded to 64 sector reads, and publishes busy plus result.
XRAM `$F000`/`$F100` hold the bounded request/response blocks. Mounts are
bound to the media generation so a replaced disk cannot serve stale data.

Kernel commands: `ls`, `cat NAME`, `stat NAME`, `mount`, `df`, `pwd`, with
`<line>: <reason>` errors and balanced stack. Shell workspace is now
`$1000-$1049`; kernel zero page is `$10-$1C`.

Not yet done: physical storage, hub, removal mid-read and keyboard
coexistence trials; writes, subdirectories, long names, seek handles.
Application loading/install remains unimplemented.

## Verification (host only)

- `sh tests/native_host.sh` — all portable components pass, including the
  new `storage_service` suite.
- `sh tests/busmodel.sh` — boot, BRK ABI, 26 shell/app cases, verified
  loader, and the new storage transcript pass.
- `sh tests/storage_host.sh`, `sh tests/fat_ro.sh` pass.
- `python3 tests/pkg_test.py`, `sh sdk/build-example.sh`,
  `python3 tests/busmodel/sdk_test.py` pass.
- `sh firmware/build.sh` builds all four RP2350 variants.

## Artifacts (not flashed)

| Variant | SHA-256 |
| --- | --- |
| `build/firmware-rp2350-ria/gizmo_ria.uf2` | `b077fc9e590e9e0554e711e455b5fd7cdb891033af5fd05ea8f1adffb48d2bdd` |
| `build/firmware-rp2350-vga/gizmo_vga.uf2` | `717c5fb017b98fae436bc67858e401f3ed40cdef7137b8c25c9a179baa248abf` |
| `build/firmware-rp2350-ria-keyboard/gizmo_ria.uf2` | `0eb87839d69cfb60427e9e33acc7ee55b891228c68a4c9c835084357be443757` |
| `build/firmware-rp2350-ria-storage/gizmo_ria.uf2` | `7236acbcaefce3b23256e2bd00487d8c23ef03a37aa352a97125d2984a43964e` |

ELF text/BSS: RIA 101,716/70,996; VGA 14,480/165,180; keyboard
96,572/71,472; keyboard+storage 106,796/73,016 bytes. The 64 KiB XRAM
buffer dominates BSS.

## Physical gate (USB serial)

- Device: RP6502 Console, VID:PID `0x2E8A:0x4001`, serial
  `278C67AA194403C6`. Rediscover with pyserial; never use the CH340
  adapter or automatic port selection.
- Known-good keyboard image preserved locally before this work; no device
  was opened in this increment.

## Next

1. Owner-authorized physical trial of the keyboard+storage candidate with
   a disposable synthetic FAT16/FAT32 drive. The acceptance procedure is in
   [docs/STORAGE.md](../../STORAGE.md): `mount`, `df`, `pwd`, `ls`, `stat`,
   `cat` (including a fragmented file and control bytes), removal and
   reinsertion, keyboard responsiveness during reads.
2. Only after that: writable FAT operations, subdirectories and handles,
   with fault injection.
3. N02 direct connection remains the next milestone; networking stays off
   by default and requires explicit enable, provisioning and pairing.

## Preservations

- Keyboard-only, VGA and storage firmware remain separate build targets.
- VGA firmware and the paired known-good recovery images are untouched.
- PicoCalc untouched; host tools remain optional.
