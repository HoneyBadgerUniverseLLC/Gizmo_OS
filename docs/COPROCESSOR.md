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

## Life acceleration v1 (gfx5)

Core 1 now runs one bounded, versioned Life generation. The board stays in
the 64 KiB worker arena and is moved with the existing arena services, so
no per-cell traffic crosses the UART.

Operation 10 (`CP_LIFE_CAPS`) reports version 1, maximum width/height 128,
the arena size and a capability bitmap (wrap, HighLife, padded stride), plus
the supported rule IDs. A worker flashed before this operation answers
status 2 (unknown operation), which a client must read as "keep the local
engine". `CP_CAPS` now reports ten operations in its second byte; older
clients that ignore that byte are unaffected.

Operation 9 (`CP_LIFESTEP`) takes 11 argument bytes:

| Byte | Field |
|---|---|
| 0 | version, must be 1 |
| 1 | width, 2..128 |
| 2 | height, 2..128 |
| 3 | flags: bit0 toroidal boundary, all other bits must be zero |
| 4 | rule: 0 = B3/S23 (Conway), 1 = B36/S23 (HighLife) |
| 5..6 | source arena offset, little endian |
| 7..8 | destination arena offset, little endian |
| 9..10 | row stride in bytes, at least ceil(width/8), little endian |

Cells are packed row-major: cell (x,y) is bit `x & 7` of byte
`y * stride + (x >> 3)`, least significant bit first. The source and
destination ranges must be disjoint and must fit entirely inside the arena,
and every byte of each row beyond the packed width is cleared in the output
so stale margin bits cannot survive. All of this is checked before a single
arena byte is written; a rejected job leaves the arena untouched and answers
status 1.

The result is three little-endian u32 values: population of the new
generation, number of cells that changed, and an FNV-1a hash of the produced
rows. A caller that downloads the board can compare the hash, and it can
compare its own population count with the worker's before replacing its
board, so a truncated or interrupted reply is never half-applied.

`tests/coproc.sh` cross-checks glider, blinker, block, lightweight
spaceship, corner wrap, HighLife, padded strides, dense pseudo-random grids
and every malformed case against an independent byte-per-cell reference.
`tests/busmodel/life_test.py` drives the same C through the 65C02 mailbox
and adds capability, legacy-worker and timeout coverage.

### TesseraGrid engine selection

TesseraGrid 0.4 (`TESSERA4.BIN`) probes `CP_LIFE_CAPS` once at startup. The
65C02 engine stays authoritative: the accelerator is off by default, `V`
toggles it when the capability is present, and the status line shows `C` or
`V`. A generation is uploaded as two 55-byte arena writes, computed by
`CP_LIFESTEP` and fetched back as four 32-byte reads; the reported
population must match the count produced while unpacking, otherwise the
generation is discarded and the CPU engine runs it instead. Any failed
command, timeout or legacy worker permanently disables the accelerator for
that session.

Measured in the host bus model (real 65C02 cycles, real firmware C):

| Path | Cycles per generation | Worker jobs |
|---|---|---|
| 65C02 engine | 52 064 | 7 graphics jobs |
| VGA core 1 engine | 59 165 (+13.6%) | 14 jobs |

The 36x22 board therefore does **not** get faster: packing, unpacking and
the 220 bytes of round-trip traffic cost more than the local computation.
The protocol exists so larger boards, heavier rules and future VGA-side
rendering can benefit, and so the split is measurable rather than assumed.
No physical measurement exists yet.

### Bench build

`build/firmware-rp2350-vga-lifecore1/gizmo_vga.uf2`
(`gizmo_vga_gfx5`, SHA256 `0575c1dde7b3a1c7d0b8a6a8e57e3f9534a8558bac9a8ce9896668c736810f9b`)
is the VGA image with the Life worker. It pairs with the existing media
RIA image; the RIA side needs no new service. `gizmo_ria_coproc2`
(SHA256 `b8b58abd6e617336b61f2d59993c550ec6f94e6ad5a52bd5403aa296658bc071`)
was rebuilt to prove the role still compiles and is not required if the
installed media RIA already runs. Nothing here has been flashed.

## Display diagnostics (gfx5)

Two further operations help characterise the residual flicker on hardware
without guessing:

| Op | Service | Arguments | Result |
|---|---|---|---|
| 0x4A | Selftest | none | none; draws the reference image into the back buffer |
| 0x4B | Stats | one counter id | u32 counter |

The reference image is eight vertical bars in palette 1..8 followed by four
solid quadrants in palette 8, 10, 12 and 15. Because its correct appearance
is known, a torn seam, a dead colour channel or a plane that has slipped
shows up immediately. The image is drawn into the back buffer only, so it
reaches the screen through one acknowledged `GFX_PRESENT`.

Counter ids: 0 presented swaps, 1 deferred swaps, 2 PIO TXSTALL bits (one
per state machine, latched when a stream runs dry), 3 plane skew in bytes
(spread of the three planes' current scan offsets). On the VGA all four are
live; on a host build without a provider the request answers bad arguments
and callers must report "no telemetry" rather than zero.

`apps/native/gfxcheck.s` drives both and prints the counters, so the
hardware test is one command. See docs/HARDWARE-TESTING.md for how to read
the numbers.
