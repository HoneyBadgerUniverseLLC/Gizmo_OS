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
data. The kernel prints its banner on TX and echoes RX bytes on TX. This is
validated against the RIA register-window model in
[tests/busmodel](../tests/busmodel).

## Test

```sh
sh tests/busmodel.sh   # builds the kernel and boots it in the host bus model
```

The test asserts the kernel boots at `$0200`, prints
`GizmoOS native kernel\r\n` through the RIA console window, then echoes a fed
input line `hello\r` back as `hello\r\n`. No stock firmware or emulator is
involved.

