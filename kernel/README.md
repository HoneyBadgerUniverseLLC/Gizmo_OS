# Native 65C02 kernel

Independent kernel and system-call ABI will live here. Existing src/ and apps/ are reference userland built against the stock RP6502 SDK until the native ABI and loader are ready. No stock firmware dependency is permitted in the standalone system's eventual runtime.

## Current state

- [kernel/src/reset.s](src/reset.s) is the independent reset entry. It
  initializes the stack, clears decimal mode, prints the banner over the
  console ABI, then enters a poll loop that echoes RX bytes back on TX with
  CR-to-CRLF translation. The reset vector is `$0200`.
- [kernel/link.ld](link.ld) links `.text` at `$0200` and keeps the NMI/RESET/IRQ
  vectors at `$FFFA-$FFFF` in the image for self-consistency. On the physical
  RP6502 the vectors are provided by the RIA register window, not SRAM; the
  host bus model mirrors that and programs the window from the image.
- [kernel/build.sh](build.sh) assembles, links and verifies the image and
  reset vector with LLVM-MOS.

## Console ABI v1 (proposed)

`$FFE0` READY: bit 7 TX ready, bit 6 RX ready. `$FFE1` TX data. `$FFE2` RX
data. The kernel prints its banner on TX and echoes RX bytes on TX.

## System-call ABI v1

Execute `BRK` followed by a signature byte (`.byte $00` with LLVM-MOS), with the call number in `A`. W65C02S returns to the instruction after the signature byte. Arguments pass in `X` and `Y`;
results return in `A` (and `X` for 16-bit values). The dispatcher
distinguishes `BRK` from a hardware IRQ by the B flag in the stacked
processor status.

| Call | Number | Args | Returns |
| --- | --- | --- | --- |
| `GET_VERSION` | `0x01` | — | `X:A` = `0x0100` (version 1.0) |
| `PUTCHAR` | `0x02` | `X` = character | — |
| `GETCHAR` | `0x03` | — | `A` = next console byte (waits) |
| unknown | other | — | `A` = `0xFF` |

The reset entry exercises the ABI directly: it prints the banner, then runs
the echo loop entirely through `GETCHAR`/`PUTCHAR`.

## Test

```sh
sh tests/busmodel.sh   # builds the kernel and boots it in the host bus model
```

The test asserts the kernel boots at `$0200`, prints
`GizmoOS native kernel\r\n`, echoes a fed input line `hello\r` back as
`hello\r\n`, and that `BRK GET_VERSION` returns `X:A = 0x0100`. No stock
firmware or emulator is involved.


The independent RIA candidate now runs a second native loop to read SRAM
back through a boot mailbox. `tests/busmodel/verified_boot_test.py` uses
the firmware's C load and verification logic to test the complete modeled
copy/readback sequence, including rejection of corrupted SRAM before the
reset vectors are installed. This does not establish physical readback.
