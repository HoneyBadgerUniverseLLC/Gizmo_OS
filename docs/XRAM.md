# XRAM allocation map

The RP6502 exposes 64 KiB of extended RAM (XRAM) through the RIA's 16-bit
XREG window, banked in and out of the 65C02's address space one 64 KiB
window at a time. Gizmo OS does not write to XRAM yet; this map reserves
regions for planned use so later phases allocate within known boundaries.

Everything below is proposed and subject to change. Nothing is allocated,
and no code reads or writes XRAM addresses beyond the current empty state.

| Range | Size | Reserved for |
| --- | --- | --- |
| 0x0000 - 0x3FFF | 16 KiB | General purpose / heap |
| 0x4000 - 0x7FFF | 16 KiB | File and directory buffers |
| 0x8000 - 0xBFFF | 16 KiB | Display / text buffers |
| 0xC000 - 0xC03F | 64 B | PSG channel block (8 channels x 8 bytes) |
| 0xC040 - 0xC07F | 64 B | OPL2 FM register block (reserved, unused) |
| 0xC080 - 0xFFFF | ~16 KiB | System / expansion |

The on-device `xram` command prints this map read-only. Rules:

- No arbitrary writes: allocations are added by explicit named regions, not
  ad-hoc addresses.
- Any future allocation documents its range, owner and lifetime here first.
- The stock RIA and VGA firmware and their own XRAM use remain untouched;
  Gizmo OS only claims regions after they are verified free.
