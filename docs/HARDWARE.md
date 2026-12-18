# Gizmo hardware reference — Picocomputer RP6502

Honey Badger Universe LLC

This document records the electrical and functional reference for the
physical PicoComputer 6502 ("Gizmo"). It is derived from Rumbledethumps'
public RP6502 project, pinned to commit `f33e5f9db8ead0920f86a4be01ab00c0e2a91a42`
(2026-12-02, release v0.45 line) and used as an electrical and functional
reference. GizmoOS is an independent implementation, with documented
RP6502-derived PIO and copied SDK tooling.

See [PROVENANCE.md](PROVENANCE.md) for license and source records.

## Status

| Item | Value | Evidence | Verified |
| --- | --- | --- | --- |
| USB device | `RP6502 Console`, VID `0x2E8A`, PID `0x4001` | `ioreg` 2026-12-04 | yes |
| USB serial | `278C67AA194403C6` | `ioreg` 2026-12-04 | yes |
| USB `bcdDevice` | `0x0100` | `ioreg` 2026-12-04 | yes |
| USB vendor string | `Raspberry Pi` | `ioreg` 2026-12-04 | yes |
| RIA MCU model | **Pico 2 W (RP2350)** | stock monitor `STATUS`: `RIA Version 0.32 W`; v0.32 build accepts only `pico2_w`/`pico2` | **confirmed** |
| VGA MCU model | **Pico 2 (RP2350)** | stock monitor `STATUS`: `VGA Version 0.32` (no W); v0.32 build accepts `pico2` | **confirmed** |
| 65C02 | WDC W65C02S, PHI2 8 MHz | observed baseline 2026-12-04 | yes |
| Main RAM | 64 KiB SRAM at `$0000-$FEFF` | official `core/wdc/sram.h` | reference |
| XRAM | 64 KiB extended RAM, banked through RIA | official `core/sys/xram.h` | reference |

The RIA/VGA MCU models are now confirmed by the stock console monitor's
`STATUS` command (read-only UART query on 2026-12-04), cross-checked against
the official v0.32 build configuration, which accepts only `pico2_w`/`pico2`
for the RIA and `pico2` for the VGA. The `W` suffix marks the Wi-Fi RIA
variant. GizmoOS therefore builds and would flash the **RP2350** variants
(`pico2_w` or `pico2` RIA, `pico2` VGA).

## System topology

```
                         +----------------------------------------+
                         |           RP6502 main board            |
                         |                                        |
  +-----------+          |   W65C02S (8 MHz PHI2)                 |
  |  RIA      |  A0-A4   |      |                                  |
  |  Pico 2 W |<---------|      | 16-bit address bus               |
  |  (RP2350) |  D0-D7   |      v                                  |
  |           |<-------->|  64 KiB SRAM ($0000-$FEFF)              |
  |           |  CS      |      |                                  |
  |           |--------->|      |  address decode: RIA window       |
  |           |  RWB     |      |  $FFE0-$FFFF                     |
  |           |--------->|      |                                  |
  |           |  PHI2    |      |                                  |
  |           |--------->|  CPU clock                              |
  |           |  RESB    |                                        |
  |           |--------->|  CPU reset (active low)                 |
  |           |  IRQB    |                                        |
  |           |<---------|  IRQ (open drain, active low)           |
  +-----------+          +----------------------------------------+
        |  PIX[3:0] + PHI2 (RIA GPIO21 -> VGA GPIO11)
        |  UART1 115200 (RIA TX4 -> VGA RX5, RIA RX5 -> VGA TX4)
        v
  +-----------+
  |  VGA      |
  |  Pico 2   |---> VGA connector (RGB DAC 6..21 except 11, HSYNC 26, VSYNC 27)
  |  (RP2350) |
  +-----------+
```

The RIA is a memory-mapped peripheral at the top of the 65C02 address space.
It does **not** carry the CPU's full 16-bit address bus; it presents a
32-byte register window decoded from address lines A0-A4 and the board's chip
select. The RIA additionally owns the CPU clock (PHI2), reset (RESB) and
interrupt (IRQB) lines, and loads 6502 memory through a self-modifying
bootstrap loop at `$FFF0` (see "Memory loading" below).

The VGA is **not** on the 65C02 bus. It is a display co-processor that the
RIA feeds over a 4-bit PIX bus; XRAM frame-buffer data is DMA'd to it. A
115200 baud UART (UART1) carries the console byte stream and, with the pins
reconfigured, a reverse-direction "backchannel" for version negotiation,
VSYNC traps and ACK/NAK.

## RIA pin map

Source: `src/host/pico/ria/sys/ria.h`, `resb.h`, `pix.h`, `com/manifold.h`,
`aud/mix.c`, `sys/vga.h` (pinned commit).

| GPIO | Signal | Direction (from RIA) | Function |
| --- | --- | --- | --- |
| 0-3 | PIX[3:0] | out | 4-bit video/data bus to VGA |
| 4 | UART1 TX | out | console/backchannel wire to VGA RX; reconfigured as backchannel RX input |
| 5 | UART1 RX | in | wire from VGA TX |
| 6 | CS | out | RIA chip select to 65C02 address decoder (window `$FFE0-$FFFF`) |
| 7 | RWB | out | read / !write to 65C02 |
| 8-15 | D[7:0] | in/out | 65C02 data bus |
| 16-20 | A[4:0] | in | low address lines selecting one of 32 RIA registers |
| 21 | PHI2 | out | 65C02 clock (default 8 MHz, PIO-generated) |
| 22 | IRQB | out (open drain) | 65C02 IRQ, active low |
| 26 | RESB | out | 65C02 reset, active low |
| 27 | AUD_R | out | right audio PWM/PIO |
| 28 | AUD_L | out | left audio PWM/PIO |
| 14 | AUD_PWM_IRQ | — | PWM-slice timing reference, not an I/O pin |
| PICO_DEFAULT_LED_PIN | LED | out | status LED (Pico 2 W CYW43 LED) |

RIA bus-control PIO state machines (`src/host/pico/ria/sys/ria.h`):

| PIO | SM | Program | Role |
| --- | --- | --- | --- |
| pio0 | 0 | `ria_cs_rwb` | chip-select / read-write decode, data-bus direction |
| pio0 | 1 | `ria_write` | 65C02 writes; side-set generates PHI2 |
| pio0 | 2 | `ria_read` | 65C02 reads |
| pio0 | 3 | `vga_backchannel_rx` | VSYNC trap / backchannel UART RX |
| pio1 | 0 | `ria_action` | memory-load bootstrap action loop |
| pio1 | 1 | `pix_tx` | PIX bus transmitter (core-fed) |
| pio1 | 3 | `pix_tx` | PIX bus stream transmitter (DMA-fed) |
| pio2 | — | `aud_pwm` | stereo audio PWM |

RIA system clock: 256 MHz (`SYS_RP2350_KHZ`), the rate the RP6502 is tested
at. PHI2 is divided from this clock.

## VGA pin map

Source: `src/host/pico/vga/sys/pix.h`, `sys/vga.c`, `scanvideo/scanvideo.c`,
`sys/ria.h`, `com/manifold.h`, `main.c` (pinned commit).

| GPIO | Signal | Direction (from VGA) | Function |
| --- | --- | --- | --- |
| 0-3 | PIX[3:0] | in | 4-bit video/data bus from RIA |
| 4 | UART1 TX | out | console wire to RIA RX |
| 5 | UART1 RX | in | wire from RIA TX; reconfigured as backchannel TX output |
| 11 | PIX_PHI2 | in | PIX bus clock (RIA PHI2 / GPIO21) |
| 6-10, 12-21 | RGB DAC | out | 15 resistor-ladder RGB bits; GPIO11 is the alpha hole / PIX clock input |
| 26 | HSYNC | out | VGA horizontal sync |
| 27 | VSYNC | out | VGA vertical sync |
| 25 | LED | out | status LED (plain Pico 2 built-in LED) |
| 23 | SMPS mode | out | Pico 2 W only; held high for clean power (VGA is a plain Pico 2, so unused) |

VGA backchannel: `RIA_BACKCHAN_PIN = MANIFOLD_UART_RX_PIN` (GPIO5), PIO1 SM3,
115200 baud, idle-high UART TX program (`ria_backchannel_tx`). The RIA
edge-triggers its VSYNC trap on the backchannel start bit; the VGA holds
ACK/NAK outside a ±2000 us window around each VSYNC.

## RIA register window (`$FFE0-$FFFF`)

The 65C02 sees the RIA as 32 bytes at `$FFE0-$FFFF`. The last six bytes are
the CPU's NMI, RESET and IRQ vectors. Register semantics follow the RP6502
interface (reference only; GizmoOS defines its own protocol on top of the
same window):

| Offset | Name | Read | Write |
| --- | --- | --- | --- |
| `$FFE0` | READY | bit 7 TX ready, bit 6 RX ready | — |
| `$FFE1` | TX | — | console byte out |
| `$FFE2` | RX | console byte in | — |
| `$FFE3` | STOR_CTL | bit 7 busy, bits 6-0 result | storage command opcode |
| `$FFE4` | RW0 data | XRAM byte at RW0 address | write XRAM byte |
| `$FFE5` | RW0 step | — | signed auto-increment for RW0 |
| `$FFE6/$FFE7` | RW0 addr | — | 16-bit XRAM address pointer |
| `$FFE8` | RW1 data | XRAM byte at RW1 address | write XRAM byte |
| `$FFE9` | RW1 step | — | signed auto-increment for RW1 |
| `$FFEA/$FFEB` | RW1 addr | — | 16-bit XRAM address pointer |
| `$FFEC` | XSTACK | pop 512-byte stack | push 512-byte stack |
| `$FFEF` | OP | — | system-call opcode latch |
| `$FFF0` | IRQ | pending IRQ flags (read acks) | enable/ack mask |
| `$FFFA-$FFFF` | vectors | NMI / RESET / IRQ | NMI / RESET / IRQ |

IRQ flag bits (reference): bit 7 VSYNC, bit 6 SIGINT (Ctrl-C).

GizmoOS adds a read-only storage service on offset `$03` (address `$FFE3`).
The command is queued by the bus callback and executed by the RIA main
loop, outside any bus phase. Request and response blocks live in XRAM at
`$F000` and `$F100`; the protocol and result codes are documented in
[STORAGE.md](STORAGE.md). The stock RP6502 firmware does not use `$FFE3`,
so this remains a GizmoOS extension to its own window, not a stock ABI.

## Memory loading (RIA → 65C02)

The RIA loads 6502 memory by driving RESB low, writing a self-modifying
bootstrap loop at `$FFF0-$FFF7`, and releasing reset. The loop copies bytes
from a 1 KiB buffer (`buf1k`) to the target address via `STA $xxxx`, then
the RIA re-asserts reset, verifies, and restores the saved reset vector.
Writes are verified after loading. This is the mechanism GizmoOS will reuse
to load its kernel image and reset vectors; GizmoOS implements its own
loader with its own timeout and verify policy.

## Reset and safe startup

Reference reset sequence (to be re-implemented independently):

1. RIA holds `RESB` low and keeps all bus lines high impedance until the
   board configuration is verified.
2. RIA initializes its register window, PHI2 rate, IRQ state and console.
3. RIA loads the kernel image and reset vectors, then releases `RESB` only
   after `$FFFC/$FFFD` (reset vector) and memory contents are valid.
4. The 65C02 fetches the reset vector and begins execution.

## Timing and contention notes

- PHI2 is PIO-generated; changing the PHI2 rate (reclock) changes the CPU
  clock divider, not the 256 MHz system clock.
- The 65C02 data bus is driven by the RIA only during a read of its window;
  `ria_cs_rwb` keeps the data bus high impedance otherwise.
- The PIX bus runs synchronously with PHI2; 4 bits per PHI2 transition.
- The backchannel UART shares a wire with console UART TX/RX and is
  reconfigured at runtime; version negotiation and ACK/NAK are paced around
  VSYNC to avoid collisions.

## Build variants

GizmoOS supports only RP2350 boards. The original Pico and Pico W (RP2040) are intentionally excluded. The physical development board uses Pico 2 W RIA and Pico 2 VGA; a separate offline Pico 2 RIA candidate has been built but not physically qualified.

| Role | Board |
| --- | --- |
| RIA, wireless | `pico2_w` (Pico 2 W, RP2350) |
| RIA, offline | `pico2` (Pico 2, RP2350) |
| VGA | `pico2` (Pico 2, RP2350) |

See [firmware/README.md](../firmware/README.md) for build commands. Do not
flash any image until the USB identity is verified and recovery is in place.
