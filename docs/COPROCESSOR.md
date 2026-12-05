# VGA coprocessor trial 1

Core 0 owns the display, scanout and UART. Core 1 owns an independent
64 KiB volatile byte arena and processes bounded requests from a four-item
queue, returning results through another four-item queue. PIO/DMA scanout
continues while work executes. Queue saturation is reported on-screen.

The first trial uses only the already tested forward console wire. The
hardware notes describe a shared-wire backchannel as well as an apparent
separate TX pin; electrical ownership must be resolved before any reverse
transmitter is enabled. No new pin is driven. This trial displays results
rather than returning them to 65C02 code. It is not yet a transparent
memory expansion or a BASIC math accelerator.

## SDK mailbox

XRAM F000: operation (1 byte), argument length (1 byte, max 61), arguments.
Write 20 hex to FFE3; poll bit 7 until clear. A zero status means UART
transmission only; XRAM F100 holds length 2 and a little-endian job id.
There is no receipt acknowledgement or retry. Storage commands are unchanged.
All multibyte operands and result bytes are little-endian.

| Op | Service | Arguments | Result |
|---|---|---|---|
| 1 | Capabilities | none | version, op count, arena size u32 |
| 2 | Multiply | two u32 | u64 |
| 3 | Dot product | pairs of signed i16 | signed i64 |
| 4 | Floating multiply | two IEEE binary32 | binary32 |
| 5 | SHA-256 | up to 61 bytes | 32-byte digest |
| 6 | CRC32 | up to 61 bytes | u32 |
| 7 | Arena write | u16 offset, 1-59 bytes | bytes written |
| 8 | Arena read | u16 offset, count 1-32 | requested bytes |

Worker statuses: 0 success, 1 bad arguments, 2 unknown operation.
Results are printed as hex bytes on VGA with job id, operation and status.
The shell command `coproc` sends 12345 * 12345; its expected eight-byte
little-endian result is B16C150900000000 (152399025). The result can appear
before or after the shell prompt. No storage changes are involved.

## Bench build

Separate read-only paired images: build/firmware-rp2350-vga-coproc1/gizmo_vga.uf2
and build/firmware-rp2350-ria-coproc1/gizmo_ria.uf2. RIA uses the owner-tested
PIO1 profile, not the untested PIO2 timing. Both build with GIZMO_COPROC=ON.
Host tests cover all eight operations, frame validation, arena bounds,
malformed requests, and the actual 65C02 shell request bytes. Both images
compiled. Physical dual-core operation, display stability and the wire
protocol still require testing. Keep Y disconnected during flashing.
Recovery images for VGA and PIO1 RIA are preserved in Gizmo-recovery.

## Return trial 2

The pinned upstream RIA and VGA com/manifold.h definitions both identify
UART1 TX4 and RX5; VGA's sys/ria.h describes the *additional* reversed RX5
backchannel used by stock firmware. This trial uses only the conventional
crossed UART pair, leaving the forward console wire unchanged. Reference
source is evidence of the intended wiring, not electrical verification on
this board. Never reverse either console pin in this build.

GIZMO_COPROC_RETURN=ON adds a result frame (type 08) with id LE16, op,
worker status and up to 32 result bytes. One job at a time is retained on
RIA until collected. Submit remains command 20 hex; fetch is 21 hex.
Fetch status 13=pending, 14=expired (1 s), 15=occupied (submit), 16=empty;
0 returns length, id LE16, op, worker status, data at XRAM F100. Timeout
must be collected before another submission. No automatic retry; stale
or mismatched replies are discarded. IDs wrap at 16 bits. The existing
IPC checksum detects common errors, not all corruptions; long USB stalls
may cause receive overrun and timeout. Use coproc then cpget; expected
first result is 01000200B16C150900000000. The reply is printed by the
65C02 shell, not the VGA worker. Verify repeated jobs and storage access.

Paired images live in build/firmware-rp2350-{vga,ria}-coproc2. Both compiled
and host protocol/timeout/shell tests passed. No reverse hardware test
performed yet. Preserve coproc1 images and keep Y disconnected while
flashing. PIO1 unchanged, storage read-only.
