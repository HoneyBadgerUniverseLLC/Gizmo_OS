# Native 65C02 kernel

Independent kernel and system-call ABI will live here. Existing src/ and apps/ are reference userland built against the stock RP6502 SDK until the native ABI and loader are ready. No stock firmware dependency is permitted in the standalone system's eventual runtime.

## Current state

- [kernel/src/reset.s](src/reset.s) is the independent reset entry. It
  initializes the stack, clears decimal mode, prints the banner over the
  console ABI, then starts the native command shell. The reset vector is `$0200`.
- [kernel/link.ld](link.ld) links `.text` at `$0200` and keeps the NMI/RESET/IRQ
  vectors at `$FFFA-$FFFF` in the image for self-consistency. On the physical
  RP6502 the vectors are provided by the RIA register window, not SRAM; the
  host bus model mirrors that and programs the window from the image.
- [kernel/build.sh](build.sh) assembles, links and verifies the image and
  reset vector with LLVM-MOS.

## Console ABI v1 (proposed)

`$FFE0` READY: bit 7 TX ready, bit 6 RX ready. `$FFE1` TX data. `$FFE2` RX
data. The kernel prints its banner on TX and launches the shell.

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
| `FILE_CREATE` | `0x04` | X:Y = low:high pointer to 215-byte app request | A = storage status |
| unknown | other | — | `A` = `0xFF` |

The reset entry exercises the ABI directly: it prints the banner, then runs
the shell entirely through `GETCHAR`/`PUTCHAR`.

## Test

```sh
sh tests/busmodel.sh   # builds the kernel and boots it in the host bus model
```

The test asserts the kernel boots at `$0200`, prints
`GizmoOS native kernel\r\n`, executes shell commands with exact expected console output, and verifies
that `BRK GET_VERSION` returns `X:A = 0x0100`. No stock
firmware or emulator is involved.


The independent RIA candidate now runs a second native loop to read SRAM
back through a boot mailbox. `tests/busmodel/verified_boot_test.py` uses
the firmware's C load and verification logic to test the complete modeled
copy/readback sequence, including rejection of corrupted SRAM before the
reset vectors are installed. This does not establish physical readback.

## Native shell (development)

The prompt is `gizmo> `. Built-in commands: `help`, `version`, `about`,
`sysinfo`, `echo [text]`, `clear`, `ascii`, `calc HH+HH`, `nim`, and the
read-only storage commands `ls`, `cat NAME`, `stat NAME`, `mount`, `df`
and `pwd`. Command names are ASCII case-insensitive; `echo` and 8.3 names
preserve case. Input is printable ASCII, at most 63 characters; CR, LF
and CRLF submit a line, backspace/DEL erase, Ctrl-C cancels. An overlong
line is discarded until submission or cancellation. The shell ignores
nonprinting input other than these controls; terminal escape-key sequences
and history are not supported. `sysinfo` reports fixed platform identity,
not detected hardware resources. No application loader is present yet.

Storage commands talk to the RIA storage service through `$FFE3` and the
XRAM blocks at `$F000`/`$F100`; the kernel never touches USB or media
directly. `cat` streams bounded chunks and prints control bytes as `\xHH`.
Errors are reported as `<line>: <reason>` and do not leave the stack
unbalanced. See [docs/STORAGE.md](../docs/STORAGE.md) for the protocol.

Kernel text starts at `$0200` and the linker prevents overlap with the
shell workspace at `$1000-$1049`. The shell owns zero-page `$10-$1C`
(string pointer, counters, listing index and file offset); the stack
occupies page one. This is a provisional kernel memory map; application
slot `$2000-$EFFF` and the storage XRAM blocks remain reserved.

The native shell passed nine physical RP6502 USB console tests, following
complete SRAM verification. Host model coverage includes the command and
input scenarios plus a storage transcript against the real service and FAT
reader. VGA and full-speed bus qualification remain pending.

The development kernel also adds `ascii`, `calc HH+HH` (8-bit hexadecimal
addition/subtraction), `nim` and the storage client. All run through the
native console ABI and pass instruction-model tests; the storage commands
have not been physically exercised. See the [native SDK](../sdk/README.md)
for the provisional application slot.

### File creation extension

The optional call 4 accepts a request wholly within $2000-$FEFF (start
$2000-$FE29). Bytes 0–12 are a NUL-terminated FAT 8.3 name, bytes 13–14
are a little-endian length (0–200), and bytes 15–214 are the data buffer.
The kernel copies the complete request into the storage mailbox and returns
the service status in A; X and Y are preserved. Status 0 means created,
5 means range error, 7 means unsupported, 11 means already exists, and
255 means the running kernel predates this optional call. No existing
file is overwritten. The write-enabled firmware is experimental; the
read-only build rejects file creation.

## Expanded native memory profile

The new loader accepts a raw image up to 57088 bytes, at $2000–$FEFF.
Kernel, shell workspace, zero page and stack remain reserved; the device
register window at $FF00 and above is never an image destination. Storage
mailboxes occupy XRAM, not CPU SRAM. Reject zero-length and inconsistent
raw-read chunks before copying; do not execute oversized images. A full-size
model load compares all bytes, and a one-byte-larger file is refused.
This profile requires newer firmware than the initial 4 KiB loader.
