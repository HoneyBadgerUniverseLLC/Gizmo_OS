# GizmoOS firmware

Independent RIA and VGA firmware for the physical Picocomputer 6502. RIA implements an experimental native kernel loader and console; VGA is still a bench diagnostic. Neither image is a qualified release. Build and model results do not establish electrical timing or physical boot.

## Build

Requirements: Pico SDK (read-only dependency, `$PICO_SDK_PATH`), Arm GNU
toolchain 14.3 at `/Applications/ArmGNUToolchain/14.3.rel1/arm-none-eabi`,
CMake 3.21+, `make`. The physical board is RP2350 only (Pico 2 W RIA, Pico 2
VGA, confirmed 2026-12-04).

```sh
firmware/build.sh   # RIA -> pico2_w, VGA -> pico2
```

Outputs land in `build/firmware-rp2350-<role>/gizmo_<role>.uf2`.

## Board identity before flashing

Never flash an image to an unverified board. Confirm the USB identity with
`tools/gizmo_hw.py verify` before any transfer. See [docs/HARDWARE.md](../docs/HARDWARE.md)
for the pin map, timing and reset notes.

## Scope

The bench bring-up has been replaced by the real RIA boot path: safe startup
(outputs high impedance, RESB held low), slow PHI2, the `$FFF0` memory-load
bootstrap loop, a swap to the kernel entry and console serving over USB.
The VGA remains a bench diagnostic until the scanvideo renderer lands.

The hardware-independent halves are host-tested with `sh tests/*.sh`; the
PIO/DMA bus layer calls into them on the real board. The boot sequence and
the bootstrap-loop patch protocol are validated in
[tests/busmodel/action_boot_test.py](../tests/busmodel/action_boot_test.py).
