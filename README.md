<p align="center"><img src="hb-classic-banner.svg" alt="Gizmo OS — Honey Badger Universe LLC" width="960"></p>

# Gizmo/OS

*Honey Badger Universe LLC*

GizmoOS is an independent operating system for the [Picocomputer 6502 (RP6502)](https://picocomputer.github.io/). It targets the physical W65C02 processor with its own kernel, system-call ABI, boot process and RIA/VGA firmware. It is not a port of Mellivora OS or Pico/OS.

The native kernel runs on physical RP6502 hardware with verified SRAM loading, independent VGA output, USB keyboard input and read-only USB FAT32 storage. Native applications run directly on the 65C02. FAT16 support is host-tested. The original stock-firmware userland remains a development reference.

## Developer preview

Version 0.1.0 is an experimental source snapshot, not a production firmware
release. The runtime retains its development version marker. No prebuilt
firmware or device-specific credentials are shipped. See the hardware and
qualification notes before building or flashing.

## Hardware requirements

GizmoOS targets RP2350 only: Pico 2 W RIA with optional networking, or Pico 2 RIA for offline operation, paired with Pico 2 VGA. Original Pico and Pico W (RP2040) are intentionally unsupported. Both RIA builds share the native kernel and application ABI. The Pico 2 W configuration has been exercised on physical hardware; the separate Pico 2 offline RIA build still needs physical qualification.

## Current hardware milestones (December 5, 2026)

- Native shell, directory navigation and application loading from USB storage.
- Native games, editors, utilities and SDK/package tooling. The former EhBASIC port is retired on this branch; Honey Badger BASIC, based on Microsoft BASIC 6502 v1.1 (MIT), is the replacement target, not yet a runnable port.
- Bounded VGA coprocessor operations with owner-confirmed multiplication result round trip; PIO1 paced bus and read-only sector cache tested on hardware.
- Optional RIA Wi-Fi client: WPA2 association, IPv4 DHCP, DNS and outbound TCP. Local IP reachability and TCP acceptance were observed from the Mac; exact test payload did not match the expected text. The owner subsequently confirmed successful HTTPGET internet retrieval on the physical machine.
- Native TesseraGrid and HTTPSGET have owner-confirmed physical tests, alongside FROG and HTTPGET. The TLS 1.2 client uses a limited fingerprint-pinned trust store and required certificate verification.

These are development milestones, not a general hardware certification or stable release. Broader HTTPS compatibility, SSH, richer graphics, sound, writable storage and persistent network configuration remain work in progress. Networking is optional and off until a local join. See [network client](docs/NETWORK-CLIENT.md), [native applications](apps/native/README.md), [legacy port inventory](docs/LEGACY-PORTS.md) and [progress](PROGRESS.md).

## Standalone development

    sh kernel/build.sh
    sh tests/busmodel.sh
    sh tests/action.sh
    python3 tests/pio_cycle_test.py
    sh firmware/build.sh
    sh firmware/build-ria-pico2.sh   # offline Pico 2 RIA

The firmware build produces experimental UF2 images. It does not flash hardware. Do not deploy until the board identity, recovery image and specific candidate are approved. See [hardware reference](docs/HARDWARE.md), [firmware](firmware/README.md) and [kernel ABI](kernel/README.md).

## Reference userland

The shell and applications below use the stock SDK while their migration to the independent ABI is developed. These builds do not qualify the standalone OS.

The native kernel includes a small USB command shell (`help`, `version`, `about`, `sysinfo`, `echo`, `clear`). This shell passes the host model and nine physical RP6502 USB console tests.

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
- [Ecosystem roadmap](docs/ECOSYSTEM.md)
- [Native SDK and packages](sdk/README.md)
- [Reference SDK applications](docs/APPLICATIONS.md)
- [Qualification](docs/QUALIFICATION.md)
- [Engineering standards](AGENTS.md)
- [Contributing](CONTRIBUTING.md)
- [Release checklist](docs/RELEASING.md)
- [Security](SECURITY.md)

## Reference shell commands
`help`, `version`, `about`, `sysinfo`, `pwd`, `ls [path]`, `cd [path]`, `stat <path>`, `cat <path>`, `df [path]`, `uptime`, `clear`, `date`, `xram`, `mkdir <path>`, `copy <src> <dst>`, `rename <src> <dst>`, `rm <path>`, `menu`, `browser`, `beep [off]`, `video [canvas]`, `run <path>`, `exit`.
Paths may be quoted (`"a name.txt"`) and may carry an RP6502 drive prefix such as `FS:`. Directory listings are read-only and capped at 64 entries. `cat` prints at most 4096 bytes and escapes control characters, so file contents cannot inject terminal escapes. `sysinfo` labels observed readings separately from platform specifications. `copy` and `rename` never overwrite an existing destination, and `rm` asks for confirmation before deleting. `menu` and `browser` open a keyboard-first Contemporary Classic interface; `j`/`k` move the focus, Enter selects, and `q` returns to the shell. The emulator exposes its host working directory through FS:, so use synthetic test directories for validation.

After building, run `sh tests/emulator.sh` for a native 6502 smoke test. Physical hardware validation remains pending.

## Honey Badger Universe LLC

Independent projects, shared engineering standards, optional interoperability. See the [Honey Badger Universe LLC portfolio](https://github.com/James-HoneyBadger).

Gizmo OS is an independent community project and is not affiliated with the Picocomputer creators.

License: proposed GPL-3.0-only for original Gizmo OS code, pending maintainer confirmation. Upstream tooling retains its own terms; audit before distribution.

Part of the [Honey Badger Universe workshop](https://github.com/James-HoneyBadger/James-HoneyBadger#philosophy--open-source-commitment). Built for curiosity; shared for anyone interested.
