# HB LDX

A Gizmo/OS companion project: an independent Honey Badger Universe microcomputer, emulator and ROM firmware compatible with the documented 6502 Anniversary Badge hardware. Formerly HB Badge; neither affiliated with nor using the original Badge firmware.

Target: 2 MHz 65C02, 2/16/32 KiB RAM, 8/16/32 KiB EPROM, seven-digit LED and bit-banged 9600 baud TTL serial. Original Badge firmware is not included.

HB LDX has a distinct memory map and peripheral interface from the RP6502. The long-term goal is shared 65C02 application engines with platform-specific I/O adapters; existing Gizmo/OS firmware and binaries remain separate.

## Development status

- Memory decoding, ROM mirroring, and write-triggered address/data latches implemented.
- A 32 KiB ROM boots on the py65 reference processor and transmits HB LDX over an instruction-timed serial TX model.
- Independent compiled C CPU (212 documented opcodes plus 44 reserved WDC NOP encodings): the same 32 KiB ROM produces the serial banner with 2, 16 and 32 KiB RAM. Scheduled active-low IRQ delivery and stack recovery independently tested. 9,600 differential tests compare the additional ALU, transfer, stack and branch instructions with py65; 76 explicit known-result indexed/indirect addressing tests and 6,930 additional addressing cases pass.
- Native 65C02 ROM now receives and echoes 8N1 serial data through the modeled active-low IRQ pin and TX latch. All 256 byte values pass; a malformed stop bit is rejected and subsequent input recovers. Half-duplex only; physical timing is not yet verified.
- Native monitor launches TesseraGrid with T or prints help with ?. The MIT KIM Uno 8x8 engine was adapted to the HB LDX console, with Conway/HighLife, preset patterns and serial cell editing. Verified in our native emulator against an independent board oracle.
- Native monitor launches HB PILOT with P on 16/32 KiB RAM; 2 KiB configurations safely return to the monitor. The Neo/OS assembly engine runs edited PILOT scripts, text, calculations, matching, conditionals, jumps and subroutines through the native serial console. 40,000 exhaustive valid packed-BCD ADC/SBC cases pass, plus an overflow boundary check.
- Native monitor launches HB BASIC with B on 32 KiB RAM. The ROM copies the audited Microsoft BASIC-derived HBBASIC interpreter into RAM, and the same IRQ serial routines drive its console. Tests run immediate math, stored FOR/NEXT, strings, arrays, IF/ELSE, INC, errors, safe unsupported LOAD/SAVE and Ctrl-C return; all three apps run successively in the same emulated machine.
- Planned: complete CPU instruction coverage, LED persistence and a more extensive ROM monitor.

The original Microsoft BASIC copyright and the explicit MIT engine notice appear only when HB BASIC starts.

This is experimental source, not a release or hardware-qualified ROM. The native CPU core implements all 256 W65C02S opcode encodings, with instruction-level timing and an explicit NMI edge API; electrical bus and interrupt timing remain approximate. The compact 8x8 TesseraGrid and initial HB PILOT/HB BASIC ports pass the tested native serial scripts; full language coverage, electrical timing, physical RAM probes and physical LED behavior are not qualified. HB BASIC accepts Ctrl-C while reading input, not during an executing loop; serial is half-duplex and LOAD/SAVE are intentionally unsupported. Decimal ADC/SBC supports valid packed-BCD operands; invalid packed-BCD operands deliberately trap.

## Build and test
Install cc65, a C99 compiler and py65 1.2.0 (reference checks only). On the Mac Studio, use the required hb-dev-job launcher, or set OUT to an appropriate external build directory on another system:

```sh
OUT=/path/to/build PYTHON=python3 ./verify.sh
```

## License
New HB LDX source: GPL-3.0-only. See LICENSE. Existing upstream components retain their original licenses and attribution, including the Microsoft BASIC and TesseraGrid MIT notices; see docs/PROVENANCE.md.

### Graphical HB LDX console

After running the verification build, start the graphical emulator from this
directory (Python 3 with Tk installed):

    python3 -m hb_ldx.gui --rom /path/to/hb_ldx.rom --library /path/to/libhb_ldx.so

The original PCB-style panel renders the actual active-low address and data
latches (seven digits and five data-bit indicators), with approximate
persistence. The monitor normally blanks the display during serial TX; this
is deliberate, not a simulated splash. To see the multiplexed display, load
the separately built original 'display_diag.rom' (shows 6502 65). This diagnostic
is for emulator testing; it has not been physically qualified.

Power and reset clear RAM; Pause and Step control execution. Use the monitor
shortcut buttons to send single bytes, or Raw key for TesseraGrid commands.
Send line appends CR; use it for BASIC and PILOT. Ctrl-C returns from BASIC
at an input prompt, /QUIT returns from PILOT, and Q exits TesseraGrid.
Wait for the firmware prompt/output to finish before sending another command
(half-duplex serial). GUI execution is instruction-timed, not wall-clock locked.
The terminal is driven by decoded firmware TX transitions, and typing schedules
actual active-low IRQ RX frames; no host-side application implementation is used.

For graphical acceptance on a running desktop (or Xvfb on Linux):

    PYTHONPATH=. python3 tests/native_gui.py /path/to/hb_ldx.rom /path/to/libhb_ldx.so /path/to/display_diag.rom
