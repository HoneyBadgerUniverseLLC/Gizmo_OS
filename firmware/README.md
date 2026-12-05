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

The experimental RIA uses a software-paced diagnostic PHI2 clock. It
serves one read or write before starting the next cycle; the PIO bus
implementation is retained for future high-speed work but not enabled by
this candidate. The boot loader runs the native copy loop, then a second
CPU loop reads the entire SRAM image into a verification mailbox. A
mismatch or timeout holds the CPU in reset. Only successful verification
allows the kernel vectors and final reset release.

The native C loader and readback state machines pass the instruction-level
65C02 model (`sh tests/busmodel.sh`), including corruption rejection at
three locations. These tests do not establish physical bus timing, GPIO
ownership or VGA output. Use a logic analyzer and recovery-capable bench
setup before hardware qualification. VGA is still a diagnostic target.

`sh tests/paced_bus.sh` compiles the actual SIO cycle implementation against
a GPIO mock and checks all 128 combinations of CS, RWB and register index.
It checks output-enable ordering, read/write callback ordering and idle bus
release, not electrical timing.

The RIA diagnostic USB console reports the current boot stage, loaded and
verified byte counts, register-access counts and reset state on connection
and stage changes. Boot failures remain reportable after late attachment;
a bounded prefix of bytes transmitted by the native CPU is retained in RAM
and printed in hex on reconnect. These reports are separate from VGA.

## Independent VGA candidate

The experimental Pico 2 VGA firmware generates 640x480 nominal 60 Hz
scanout using synchronized PIO streams and DMA. It drives a single green
DAC bit for monochrome text; GPIO11 remains input. The 80x30 text console
uses 8x8 ASCII glyphs doubled vertically, an underline cursor, scrolling
and the shell's clear sequence. UART1 RX GPIO5 consumes framed console
messages from RIA TX GPIO4 at 115200 baud. The reverse link is disabled;
keyboard input remains on RIA USB. This is a paired firmware experiment,
not a stock-VGA-compatible transport. Flash and verify the VGA first; do
not enable RIA UART TX while stock VGA may be driving the same wire.
`sh tests/vga_raster.sh` validates the generated timing words, blanking,
glyphs and framed console rendering on the host. Actual scanout and wire
behavior must be checked on hardware.
