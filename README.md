# Gizmo OS
**Honey Badger Universe · Mellivora family**

Experimental native 65C02 operating environment for the Rumbledethumps Picocomputer (RP6502). Initial milestone: a small shell running as an ordinary RP6502 program, not replacement RIA or VGA firmware.

Status: 0.1.0-dev, scaffold; macOS host smoke test and native cross-build passed; emulator smoke test passed; hardware execution not yet verified.

## Build
Install CMake 3.28+, Python 3, and LLVM-MOS SDK using the [official RP6502 instructions](https://picocomputer.github.io/sdk.html#sdk-install). Put its bin directory on PATH, or set CMAKE_PREFIX_PATH to the SDK installation. On this Mac the verified SDK is at ~/.local/opt/llvm-mos-v23.4.0.

    cmake --preset llvm-mos/Release -DCMAKE_PREFIX_PATH="$HOME/.local/opt/llvm-mos-v23.4.0"
    cmake --build --preset llvm-mos/Release
    sh tests/smoke.sh

The host smoke test does not establish 6502 compatibility. No automatic deployment, telemetry, AI or network dependency at runtime. SDK bootstrap requires network access; downloaded tooling is retained locally.

## Design
See [architecture](docs/ARCHITECTURE.md), [roadmap](docs/ROADMAP.md), [standards](AGENTS.md) and [release checklist](docs/RELEASING.md).

License: proposed GPL-3.0-only for original Gizmo OS code, pending maintainer confirmation. Upstream tooling retains its own terms; audit before distribution.

## Shell commands
`help`, `version`, `about`, `sysinfo`, `pwd`, `ls [path]`, `exit`.
Directory listings are read-only and capped at 64 entries. The emulator exposes its host working directory through FS:, so use synthetic test directories for validation.

After building, run `sh tests/emulator.sh` for a native 6502 smoke test. Physical hardware validation remains pending.
