# HB_BADGE

A Gizmo/OS companion project: an independent Honey Badger Universe emulator and ROM firmware for the 6502 Anniversary Badge.

Target: 2 MHz 65C02, 2/16/32 KiB RAM, 8/16/32 KiB EPROM, seven-digit LED and bit-banged 9600 baud TTL serial. Original Badge firmware is not included.

HB_BADGE has a distinct memory map and peripheral interface from the RP6502. The long-term goal is shared 65C02 application engines with platform-specific I/O adapters; existing Gizmo/OS firmware and binaries remain separate.

## Development status

- Memory decoding, ROM mirroring, and write-triggered address/data latches implemented.
- A 32 KiB ROM boots on the py65 reference processor and transmits HB_BADGE over an instruction-timed serial TX model.
- Independent compiled C CPU (81 implemented opcodes): the same 32 KiB ROM produces the serial banner with 2, 16 and 32 KiB RAM. Scheduled active-low IRQ delivery and stack recovery independently tested. 9,600 differential tests compare the additional ALU, transfer, stack and branch instructions with py65; 76 explicit known-result indexed/indirect addressing tests pass.
- Native 65C02 ROM now receives and echoes 8N1 serial data through the modeled active-low IRQ pin and TX latch. All 256 byte values pass; a malformed stop bit is rejected and subsequent input recovers. Half-duplex only; physical timing is not yet verified.
- Native monitor launches TesseraGrid with T or prints help with ?. The MIT KIM Uno 8x8 engine was adapted to the Badge console, with Conway/HighLife, preset patterns and serial cell editing. Verified in our native emulator against an independent board oracle.
- Planned: complete instruction coverage, LED persistence, extended ROM monitor, HB BASIC and HB PILOT.

This is experimental source, not a release or hardware-qualified ROM. The native CPU core deliberately traps unsupported opcodes; it is instruction-timed, not cycle-exact, and uses the existing Python hardware bus. The first TesseraGrid port is emulator-qualified for its compact 8x8 functionality; HB BASIC, HB PILOT and the macOS UI are not yet qualified. Decimal-mode ADC/SBC remain unsupported.

## Build and test
Install cc65, a C99 compiler and py65 1.2.0 (reference checks only). On the Mac Studio, use the required hb-dev-job launcher, or set OUT to an appropriate external build directory on another system:

```sh
OUT=/path/to/build PYTHON=python3 ./verify.sh
```

## License
New HB_BADGE source: GPL-3.0-only. See LICENSE. Existing upstream components will retain their original licenses and attribution; see docs/PROVENANCE.md.
