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

## RP2350 RIA editions

- Pico 2 W: optional Wi-Fi and certificate-verified TLS, with the existing TLS4 candidate.
- Pico 2: same native kernel, PIO1 paced bus, keyboard, read-only FAT storage and paired VGA coprocessor protocol, without wireless libraries.
- VGA: Pico 2, unchanged.
- Pico and Pico W (RP2040): deliberately unsupported; configuration is rejected.

Build the offline RIA with `sh firmware/build-ria-pico2.sh`. The distinct output is `build/firmware-rp2350-ria-pico2-offline/gizmo_ria_pico2_offline.uf2`. Picotool reports board `pico2` and program `gizmo_ria_pico2_offline`. Offline network commands are unsupported. Use the existing matched coproc2 VGA and verify the actual RIA board and manifold wiring first. This new variant is build/model tested, not yet physically qualified. No changes to the working Pico 2 W firmware are needed.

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

## Standalone keyboard candidate

`sh firmware/build.sh` also builds `build/firmware-rp2350-ria-keyboard/gizmo_ria.uf2`,
using `GIZMO_KEYBOARD_HOST=ON`. The regular RIA USB serial device build
and VGA build remain separate. The keyboard build uses the native RP2350
USB controller in host mode with TinyUSB; it cannot provide the Mac USB
serial console at the same time. The independent VGA firmware is unchanged.
The boot keyboard decoder supports US ASCII, Shift, Caps Lock (software
state only), Enter, Backspace, Delete and Ctrl-C. Held keys produce a single
character until released; typematic repeat, keyboard LEDs, non-boot HID
layouts and Bluetooth are not implemented. Malformed or rollover reports
are ignored, and the bounded queue backpressures the RIA RX FIFO. Host
queue overflow counts dropped new characters; physical enumeration,
USB interrupt effects on paced bus timing, and hub behavior are untested.

Hardware trial: first verify exact RIA identity in BOOTSEL, and the
known-good paired recovery UF2. Load with verification **without** `-x`
so it stays in BOOTSEL. Disconnect the Mac USB data cable before booting
this host image. Power the machine through its documented VGA power input
and connect a wired USB keyboard via the usual RIA host adapter. Refer to
https://picocomputer.github.io/pico.html for the standard hardware wiring.
Do not connect the running RIA host port to a Mac USB host. To restore
serial operation, power off and enter BOOTSEL before reconnecting the Mac.
Test help, version, echo, editing, Ctrl-C, keyboard replug and cold boot.
Boot failures should appear on the VGA monitor in the keyboard variant.

`sh tests/keyboard.sh` covers report translation, held/released keys,
modifiers, rollover, bounds and keyboard-to-RIA FIFO integration.

## Storage candidate

`sh firmware/build.sh` also builds
`build/firmware-rp2350-ria-storage/gizmo_ria.uf2` with
`GIZMO_KEYBOARD_HOST=ON` and `GIZMO_STORAGE_HOST=ON`. It keeps the
keyboard-only image separate. The RIA storage service v1 owns the mounted
volume, serves `ls`, `cat`, `stat`, `mount`, `df` and `pwd` to the native
65C02 shell, and executes commands from the main loop so USB transfers
never run inside a bus phase. Commands are bounded to 64 media reads and
the MSC transport keeps a 750 ms deadline. The response is read-only;
there is no write path. See [docs/STORAGE.md](../docs/STORAGE.md).

The service, transport mocks and 65C02 transcript pass on the host. No
physical USB medium has been accessed. A physical trial needs owner
approval, a disposable synthetic USB drive and the normal keyboard/hub
cabling; a failed or timed-out read is reported to the shell, not retried
indefinitely.

## Network diagnostic candidate (experimental)

`-DGIZMO_NET_DIAG=ON` adds the bounded, authenticated diagnostic protocol
(`common/net_diag.c`) and a CYW43/lwIP poll-mode listener
(`ria/net_link.c`) serving `version`, `status`, `help` and `mount` on TCP
45173. It is off by default and requires a local, git-ignored
`ria/net_credentials.h`; without it the option is refused with an
explanation and the other variants build unchanged. When the file exists,
`firmware/build.sh` also produces
`build/firmware-rp2350-ria-storage-net/gizmo_ria.uf2`.

`ria/lwipopts.h` disables sockets, DNS, raw and IPv6 to keep RAM for the
bus and USB host. The protocol allocates nothing and caps itself at two
connections, 96-byte payloads, a 5 s handshake, a 120 s idle timeout and
128 commands per session. Association and DHCP run from the main loop after
kernel release, so boot never depends on a network.

The link has been compiled only. It has never associated with an access
point or accepted a connection, and Wi-Fi coexistence with the USB host and
storage is unmeasured. See [docs/DIRECT-CONNECT.md](../docs/DIRECT-CONNECT.md)
for the protocol, provisioning and the owner acceptance procedure.
