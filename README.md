# Gizmo
**Honey Badger Universe · Mellivora family**

Experimental native 65C02 operating environment for the Rumbledethumps Picocomputer (RP6502). Initial milestone: a small shell running as an ordinary RP6502 program, not replacement RIA or VGA firmware.

Status: 0.1.0-dev, scaffold; hardware execution not yet verified.

## Build
Install CMake 3.28+, Python 3, and LLVM-MOS SDK using the [official RP6502 instructions](https://picocomputer.github.io/sdk.html#sdk-install). Put its bin directory on PATH.

    cmake --preset llvm-mos/Release
    cmake --build --preset llvm-mos/Release
    sh tests/smoke.sh

The host smoke test does not establish 6502 compatibility. No automatic deployment, telemetry, AI or network dependency at runtime. SDK bootstrap requires network access; downloaded tooling is retained locally.

## Design
See [architecture](docs/ARCHITECTURE.md), [roadmap](docs/ROADMAP.md), [standards](AGENTS.md) and [release checklist](docs/RELEASING.md).

License: proposed GPL-3.0-only for original Gizmo code, pending maintainer confirmation. Upstream tooling retains its own terms; audit before distribution.
