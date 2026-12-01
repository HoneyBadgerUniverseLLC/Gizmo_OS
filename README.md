<p align="center"><img src="hb-classic-banner.svg" alt="Gizmo OS — Honey Badger Universe LLC" width="960"></p>

# Gizmo OS

*Honey Badger Universe LLC*
**Honey Badger Universe LLC · independent operating environment**

A practical native 65C02 operating environment for the [Picocomputer 6502 (RP6502)](https://picocomputer.github.io/), a homebrew computer pairing a physical 65C02 with dedicated microcontroller-based peripheral and video services. Gizmo OS is an independent Honey Badger Universe LLC project, not a port of Mellivora OS or Pico/OS, and it runs as an ordinary RP6502 program — it is not replacement RIA or VGA firmware.

Status: 0.1.0-dev. Host regression tests, native cross-build, emulator regression tests and a resource budget check all pass. Hardware discovery and identity verification are implemented and tested; physical execution awaits maintainer approval.

## Direction

- Native 65C02 software using documented RP6502 interfaces.
- A useful keyboard-driven shell, diagnostics and filesystem tools.
- A readable Contemporary Classic interface adapted to the hardware.
- Incremental graphics, audio and native application support.
- Optional host interoperability, never a required companion application.
- Local-first operation, transparent behavior and no telemetry.

Existing RIA and VGA firmware remain intact.

## Build
Install CMake 3.28+, Python 3, and the LLVM-MOS SDK using the [official RP6502 instructions](https://picocomputer.github.io/sdk.html#sdk-install). Put its bin directory on PATH, or set CMAKE_PREFIX_PATH to the SDK installation. On this Mac the verified SDK is at ~/.local/opt/llvm-mos-v23.4.0.

    cmake --preset llvm-mos/Release -DCMAKE_PREFIX_PATH="$HOME/.local/opt/llvm-mos-v23.4.0"
    cmake --build --preset llvm-mos/Release

The Release preset compiles with `-Os` (the LLVM-MOS SDK's recommended
size optimization for MOS targets). The build also runs the resource budget
check and reports the RAM footprint.

## Test
    sh tests/smoke.sh    # host regression test of the C core
    ctest --test-dir build/llvm-mos/release --output-on-failure   # emulator regression
    sh tests/budget.sh   # resource budget report and check
    python3 tests/hw_test.py   # hardware identity safeguards

The host smoke test does not establish 6502 compatibility. No automatic deployment, telemetry, AI or network dependency at runtime. SDK bootstrap requires network access; downloaded tooling is retained locally.

## Hardware
Find and verify the physical Picocomputer without touching other devices:

    python3 tools/gizmo_hw.py discover
    python3 tools/gizmo_hw.py verify
    python3 tools/gizmo_hw.py conflicts

The tool matches the exact USB vendor ID, product ID and serial number, and refuses access on an ambiguous or missing match. The optional read-only host companion is `python3 tools/gizmo_link.py` (`ports`, `verify`, `exec`, `diagnose`); write transfers are refused until separately approved. See [hardware testing](docs/HARDWARE-TESTING.md) before running anything on the machine.

## Documentation
- [Architecture and boundaries](docs/ARCHITECTURE.md)
- [Development roadmap](docs/ROADMAP.md)
- [Applications](docs/APPLICATIONS.md)
- [Qualification](docs/QUALIFICATION.md)
- [Engineering standards](AGENTS.md)
- [Contributing](CONTRIBUTING.md)
- [Release checklist](docs/RELEASING.md)
- [Security](SECURITY.md)

## Shell commands
`help`, `version`, `about`, `sysinfo`, `pwd`, `ls [path]`, `cd [path]`, `stat <path>`, `cat <path>`, `df [path]`, `uptime`, `clear`, `date`, `xram`, `mkdir <path>`, `copy <src> <dst>`, `rename <src> <dst>`, `rm <path>`, `menu`, `browser`, `beep [off]`, `video [canvas]`, `run <path>`, `exit`.
Paths may be quoted (`"a name.txt"`) and may carry an RP6502 drive prefix such as `FS:`. Directory listings are read-only and capped at 64 entries. `cat` prints at most 4096 bytes and escapes control characters, so file contents cannot inject terminal escapes. `sysinfo` labels observed readings separately from platform specifications. `copy` and `rename` never overwrite an existing destination, and `rm` asks for confirmation before deleting. `menu` and `browser` open a keyboard-first Contemporary Classic interface; `j`/`k` move the focus, Enter selects, and `q` returns to the shell. The emulator exposes its host working directory through FS:, so use synthetic test directories for validation.

After building, run `sh tests/emulator.sh` for a native 6502 smoke test. Physical hardware validation remains pending.

## Honey Badger Universe LLC

Independent projects, shared engineering standards, optional interoperability. See the [Honey Badger Universe LLC portfolio](https://github.com/James-HoneyBadger).

Gizmo OS is an independent community project and is not affiliated with the Picocomputer creators.

License: proposed GPL-3.0-only for original Gizmo OS code, pending maintainer confirmation. Upstream tooling retains its own terms; audit before distribution.
