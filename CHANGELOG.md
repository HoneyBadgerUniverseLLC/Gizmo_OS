# Changelog

## 0.1.0 — Developer preview (2026-12-05)

First experimental source snapshot. Native 65C02 kernel and ABI, USB keyboard,
read-only FAT storage, VGA coprocessor, native application SDK and optional
Wi-Fi client. Physical milestones are documented in README and QUALIFICATION.
No firmware binaries are distributed; newer integration work is not included.
The reference userland and standalone OS have separate qualification scopes.

### Development history leading to this preview
- Established the public repository foundation and project documentation.
- Stable-release and broader physical qualification remain pending.
- Initial HB template and RP6502 SDK foundation.
- Minimal native shell, host smoke test, architecture and phased roadmap.
- Added platform adapter, live CPU clock and runtime diagnostics, current directory and bounded read-only directory listing.
- Verified native shell and filesystem commands in RP6502 emulator 0.44 using synthetic files.
- Phase 01 baseline hardening: robust command parsing (leading/trailing and tab whitespace, blank lines), LF/CR/CRLF and EOF input handling, oversized-input recovery, and storage error reporting.
- Resource budget check in the native build and tests/budget.sh, reporting packaged ROM size separately from RAM footprint (tools/gizmo_size.py).
- Native emulator regression test wired into ctest (tests/native/shell_test.py).
- Hardware discovery and identity verification tool with safeguard unit tests (tools/gizmo_hw.py, tests/hw_test.py).
- Upstream license audit in docs/PROVENANCE.md; hardware testing procedure in docs/HARDWARE-TESTING.md.
- Phase 02 shell and read-only filesystem: small command registry, quoted-path and backslash tokenizer, argument validation, and the cd, stat, cat and df commands.
- Bounded and sanitized file viewing: cat caps output at 4096 bytes and escapes control bytes, and ls sanitizes filenames, preventing terminal escape injection.
- Native Release now builds with -Os (the LLVM-MOS SDK's recommended size optimization), cutting the RAM image from ~51 KiB to ~15 KiB.
- Emulator regression coverage for empty directories, long and missing paths, binary files, truncation, quoted paths and drive prefixes.
- Phase 03 system utilities: extended sysinfo with observed code page, terminal size and caps state, clearly separated from platform specifications.
- Added uptime, clear (VT100 clear-and-home), read-only date/time and an xram command printing the proposed XRAM allocation map (docs/XRAM.md).
- Physical qualification checklist in docs/HARDWARE-TESTING.md covering the new commands.
- Phase 04 safe file management: mkdir, copy, rename and confirmation-gated rm.
- copy never overwrites (O_EXCL / FatFs FA_CREATE_NEW); rename refuses an existing destination; partial copies are removed on error.
- Documented file-management atomicity limitations in docs/ARCHITECTURE.md; emulator and host regression coverage for success, collision, failure and cancellation.
- Phase 05 Contemporary Classic text interface: keyboard-first menu and file browser drawn with VT color and reverse-video sequences.
- The console's readline layer consumes arrow escape sequences, so navigation uses j/k keys with enter to select and q to quit, documented in docs/ARCHITECTURE.md.
- Scripted emulator navigation and 640x480 PNG screenshots in tests/native/interface_test.py, wired into ctest as gizmo.interface.
- Phase 06 graphics and sound foundations: beep drives one PSG channel (440 Hz square) and video selects a VGA canvas and restores the console.
- Studied the RP6502 XREG video/audio model and documented it in docs/ARCHITECTURE.md; explicit PSG and OPL2 XRAM reservations in docs/XRAM.md.
- Deterministic emulator checks: frame CRC comparison for the canvas switch and a non-silence WAV recording for the PSG tone.
- Phase 07 native applications and SDK: sample C and 6502 assembly applications (apps/), a run command that execs another ROM, and an application model document (docs/APPLICATIONS.md).
- Documented the RP6502 executable format, argv caveat and launcher/return-to-shell semantics; raised the RAM image budget to 28 KiB to cover the run command.
- Phase 08 optional HB Link interoperability: an opt-in, read-only serial adapter (tools/gizmo_link.py) with identity-verified device selection, timeouts, a mock transport and refused write operations.
- Transport unit tests in tests/link_test.py; wired into the host CI checks.
- Phase 09 qualification: clean rebuild from an empty tree with no warnings, full test matrix pass, and an evidence-backed checklist in docs/QUALIFICATION.md with unresolved items marked.
- Applications now receive argc/argv by overriding __argv_mem; the sample C application demonstrates it and the emulator test checks argv[0].
