# Honey Badger BASIC (Microsoft BASIC 6502 v1.1)

Replacement for the retired EhBASIC port. Status: port pending, not runnable.

Upstream: https://github.com/microsoft/BASIC-M6502 (MIT). Preserve Microsoft's copyright and complete license in source and binary distributions. Do not import code from other ports without verifying its license and provenance.

Target: standalone W65C02 executable at $2000, using GizmoOS public console and loader interfaces. Preserve kernel workspace and restore OS context on exit. Build with a reproducible pinned upstream revision and a compatible assembler. Implement and test console input/output, cold/warm start, floating-point arithmetic, strings, loops, and exit; add filesystem LOAD/SAVE only after the core works. No EhBASIC code or binaries in the replacement.

The OS remains GPLv3; the separately distributed Microsoft interpreter retains MIT terms. New port code should be MIT where copyright authorization permits.

Product name: Honey Badger BASIC. Native executable target: HBBASIC.BIN. Preserve Microsoft attribution; the new name identifies the GizmoOS port, not the original upstream work.
