# GizmoOS firmware

Independent RIA and VGA firmware for the physical Picocomputer 6502. These
are **bench-only** targets today: they bring up both RP2350/RP2040 cores,
exercise the inter-core FIFO, and prove the toolchain and UF2 packaging. They
do not drive the 65C02 bus, VGA output, storage, audio or any external GPIO,
and must never be flashed or described as a working OS.

## Build

Requirements: Pico SDK (read-only dependency, `$PICO_SDK_PATH`), Arm GNU
toolchain 14.3 at `/Applications/ArmGNUToolchain/14.3.rel1/arm-none-eabi`,
CMake 3.21+, `make`.

```sh
firmware/build.sh rp2350   # RIA -> pico2_w, VGA -> pico2 (likely physical boards)
firmware/build.sh rp2040   # RIA/VGA -> pico (legacy board revision)
```

Outputs land in `build/firmware-<mcu>-<role>/gizmo_<role>.uf2`.

## Board identity before flashing

Never flash an image to an unverified board. Confirm the exact board revision
(RP2040 `pico` vs RP2350 `pico2_w`/`pico2`) and verify the USB identity with
`tools/gizmo_hw.py verify` before any transfer. See [docs/HARDWARE.md](../docs/HARDWARE.md)
for the pin map, timing and reset notes.

## Scope

The next increments replace the bench bring-up with real, electrically safe
start-up: outputs high impedance until board configuration is verified, RESB
held low, PHI2 managed, memory loaded and verified, and only then reset
released. Each increment is built and host-tested before any physical use.

The hardware-independent half of the RIA lives in [common/ria_core.c](common/ria_core.c)
and is host-tested unchanged with `sh tests/ria_core.sh`. The PIO/DMA bus
layer will call into it on the real board.
