# Honey Badger BASIC (Microsoft BASIC 6502 v1.1)

Replacement for the retired EhBASIC port. Status: original Microsoft source and MIT license imported; native adapter and build pending, not runnable.

Upstream: https://github.com/microsoft/BASIC-M6502 (MIT). Preserve Microsoft's copyright and complete license in source and binary distributions. Do not import code from other ports without verifying its license and provenance.

Target: standalone W65C02 executable at $2000, using GizmoOS public console and loader interfaces. Preserve kernel workspace and restore OS context on exit. Build with a reproducible pinned upstream revision and a compatible assembler. Implement and test console input/output, cold/warm start, floating-point arithmetic, strings, loops, and exit; add filesystem LOAD/SAVE only after the core works. No EhBASIC code or binaries in the replacement.

The OS remains GPLv3; the separately distributed Microsoft interpreter retains MIT terms. New port code should be MIT where copyright authorization permits.

Product name: Honey Badger BASIC. Native executable target: HBBASIC.BIN. Preserve Microsoft attribution; the new name identifies the GizmoOS port, not the original upstream work.

## Imported upstream snapshot

Source tree: `7460af2c03ae19c0e60ff327489229d2005b9357`.
Source blob: `51c07c918deb2c9ff2c13c6c472d1a5826be6a9e`.
License blob: `cfb1aba89130ba02027a6d1be0903d658c5592af`.
The original historical assembler dialect requires conversion or a compatible assembler before native integration. Keep upstream files unmodified; place platform adaptations separately.
