# Native development handoff status

**Baseline:** 35737e4. N01 storage: `3b2f2c1`, `fe789dd`. N02 protocol
and Wi-Fi link: `9eb85ea`.
**Date:** 2026-12-05
**Owner gate:** no physical access, flash, reset, tags or releases.

## N01 Storage — read-only path qualified on hardware

The owner ran the acceptance set on the physical machine against a real
4 GB FAT32 drive and reported success: mount, `ls`, `stat` on files and
directories, and `cat` of a real file, with a missing name reporting
`not found`. Read-only storage is therefore qualified at the level of
"enumerate, mount, list, stat and read", with keyboard and mass storage
sharing one host port.

Caveat: apart from `mount` and `ls`, those results are owner-reported
rather than transcribed, because the keyboard-host build exposes no USB
serial console. Removal/reinsertion was not separately reported for this
build. Writes, subdirectories, long names and seek handles are not
implemented.

Device: v1.1 `214feabf…`. Source: v1.2 `30ae2476…`, differing only in the
`cat`-on-directory message.

## Storage ABI v1 (v1.2 in source)

The read-only path is now end to end on the host: FAT16/FAT32 root reader →
TinyUSB MSC transport (mock-tested) → storage service v1 → native 65C02
shell. `$FFE3` queues one command; the RIA main loop runs it outside every
bus phase, bounded to 64 sector reads, and publishes busy plus result.
XRAM `$F000`/`$F100` hold the bounded request/response blocks. Mounts are
bound to the media generation so a replaced disk cannot serve stale data.

Kernel commands: `ls`, `cat NAME`, `stat NAME`, `mount`, `df`, `pwd`, with
`<line>: <reason>` errors and balanced stack. Shell workspace is now
`$1000-$1049`; kernel zero page is `$10-$1C`.

Not yet done: physical storage, hub, removal mid-read and keyboard
coexistence trials; writes, subdirectories, long names, seek handles.
Application loading/install remains unimplemented.

## N02 Direct connection — protocol and client

Diagnostic protocol v1 is implemented and host-tested: HMAC-SHA256-tagged
frames, pairing-key handshake, session-key transport, strictly increasing
sequences, nonce replay rejection, handshake/idle expiry, command gap,
128-command budget and two bounded connections. The allowlist is `version`,
`help`, `status` and `mount`; there is no write, flash, reset, memory or
command-execution path. `tools/gizmo_diag.py` is the Mac client and
self-tests against the same C code on a loopback socket.

`firmware/ria/net_link.c` adds CYW43 association with exponential backoff
and an lwIP poll-mode listener on TCP 45173, started after kernel release.
Credentials come from a git-ignored `firmware/ria/net_credentials.h`; the
build option is refused clearly when it is missing.

**Flash state:** the keyboard-plus-storage candidate (`7236acbc…`) was
written to the RIA with verification on 2026-12-05 and rebooted
standalone. The owner confirmed a physical mount on a real 4 GB FAT32
drive: `GizmoOS storage v1.0: 7825400 sectors, FAT32, mounted read-only`.
That is the first hardware evidence for the native storage path. The owner
then reported that `ls` listed the root directory successfully, so enumera-
tion, FAT32 parsing, the root cluster chain and the service mailbox are
confirmed on hardware. Entry formatting, file reads, removal/reinsertion
and keyboard-during-read are still unobserved.

Host coverage now includes `tests/fat_ro_geometry_test.c`, which reproduces
the drive's dimensions (4 KiB clusters, 977,196 clusters, multi-cluster
root, fragmented file) with synthesised sectors. The installed image
before the flash was preserved as
`~/Gizmo-recovery/ria-pre-storage-2026-12-05.uf2` (SHA-256 `f39d7c5a…`).

**Fixed after physical use:** shell workspace variables had stayed at
`$0C40-$0C49` after the move to `$1000`, so they overwrote the string table
and corrupted the invalid-name message; bare `cat`/`stat` also fell through
to "Unknown command". Both fixed, with a build-time guard against workspace
addresses inside kernel text. The corrected candidate `1da94fe8…` is now
flashed and verified on the device (preserved in recovery) and is awaiting
a boot transcript.

**Flashed, awaiting boot:** `stat` on a directory and `cat` on a missing
name failed on the physical drive because a full `fat_ro_find` exhausted the
per-command read budget and the directory reader re-read one sector per
entry. Fixed with a one-sector directory cache, a 256-read bound and a
distinct `STORAGE_BUDGET` result, which makes storage v1.1. Candidate
`214feabf…` booted on hardware. `cat` on a directory printed a generic
"not supported"; that now reports `is a directory; use ls` as storage v1.2
(`30ae247…`), which needs a flash.

**Not qualified:** the Wi-Fi link has only been compiled, with synthetic
placeholder credentials, and that build was deleted. No association, no
connection, no coexistence measurement. Do not flash or claim networking
until an owner-authorized session succeeds.

## Write layer (host only)

`fat_rw` implements create/delete/rename with no overwrite path, bounded
allocation, both FAT copies updated, and commit ordering that can only leak
clusters when interrupted. `fat_rw_check` detects leaks. Tests inject a
failure at every write of a create and a delete and require existing files
to stay byte-identical.

It is not linked into firmware and the MSC transport has no write command,
so the device remains read-only. Source and device now match: storage v1.2
`bd6db7d8…` is flashed and verified, differing from the qualified v1.1 only
by the `cat`-on-directory message and two device-unused struct fields.
Boot on v1.2 is not yet observed.

## Read-write path (build-gated, never flashed)

`GIZMO_STORAGE_WRITE=ON` adds `tuh_msc_write10`, the `WRITE`/`DELETE`/`RENAME`
ABI commands and the `write`/`del`/`ren` shell commands. The transport reuses
the read state machine, so residue, timeout, quarantine, removal and
generation checks apply unchanged; the service adds results 11 (exists) and
12 (no free cluster); the FAT layer keeps the crash-safe ordering described
in docs/STORAGE.md.

Host evidence: transport mock with direction/generation/failure cases;
service-level create/read-back/delete/rename/fault injection on a real FAT16
volume; a 65C02 model transcript against a writable image; plus the usual
suites. All pass.

The device now runs the read-only candidate `a0bab5f1…` (107,268 text /
73,548 BSS), flashed and verified twice; it reports `not supported` for the
write commands because no media write callback exists in that image. The
writable candidate `d7df4802…` must not be flashed without owner approval
and a throwaway drive.

## Loader prerequisite: raw READ

`READ` (`$09`) returns verbatim file bytes in bounded chunks (u16 consumed,
then up to 253 bytes), because `CAT` escapes control bytes and would corrupt
a binary image. Host-tested for byte fidelity, chunk reassembly of a 700-byte
file, end-of-data, directory refusal and missing names. No loader exists yet;
this only removes the escaping obstacle.

## Verification (host only)

- `sh tests/native_host.sh` — all portable components pass, including
  `storage_service`, `sha256` and `net_diag`.
- `sh tests/net_diag.sh` — crypto vectors, protocol fault injection and the
  Mac client against the real protocol code on loopback.
- `sh tests/busmodel.sh` — boot, BRK ABI, 26 shell/app cases, verified
  loader, and the new storage transcript pass.
- `sh tests/storage_host.sh`, `sh tests/fat_ro.sh` pass.
- `python3 tests/pkg_test.py`, `sh sdk/build-example.sh`,
  `python3 tests/busmodel/sdk_test.py` pass.
- `sh firmware/build.sh` builds all four RP2350 variants.

## Artifacts (not flashed)

| Variant | SHA-256 |
| --- | --- |
| `build/firmware-rp2350-ria/gizmo_ria.uf2` | `b077fc9e590e9e0554e711e455b5fd7cdb891033af5fd05ea8f1adffb48d2bdd` |
| `build/firmware-rp2350-vga/gizmo_vga.uf2` | `717c5fb017b98fae436bc67858e401f3ed40cdef7137b8c25c9a179baa248abf` |
| `build/firmware-rp2350-ria-keyboard/gizmo_ria.uf2` | `0eb87839d69cfb60427e9e33acc7ee55b891228c68a4c9c835084357be443757` |
| `build/firmware-rp2350-ria-storage/gizmo_ria.uf2` | `7236acbcaefce3b23256e2bd00487d8c23ef03a37aa352a97125d2984a43964e` |

ELF text/BSS: RIA 101,716/70,996; VGA 14,480/165,180; keyboard
96,572/71,472; keyboard+storage 106,796/73,016 bytes. The 64 KiB XRAM
buffer dominates BSS.

## Physical gate (USB serial)

- Device: RP6502 Console, VID:PID `0x2E8A:0x4001`, serial
  `278C67AA194403C6`. Rediscover with pyserial; never use the CH340
  adapter or automatic port selection.
- Known-good keyboard image preserved locally before this work; no device
  was opened in this increment.

## Next

1. Observe the flashed storage candidate: disconnect the Mac, reconnect
   keyboard/hub/drive, power on, and record `mount`, `df`, `pwd`, `ls`,
   `stat`, `cat`, pull and reinsert. Nothing about it is physically proven
   until that transcript exists.
2. Owner decision and authorization for the direct connection: local
   network, credentials, pairing key, and a live `version`/`status`/`mount`
   session from the Mac. See [docs/DIRECT-CONNECT.md](../../DIRECT-CONNECT.md).
3. Only after that: writable FAT operations, subdirectories and handles,
   with fault injection.
4. Networking stays off by default and requires explicit enable,
   provisioning and pairing; no public listener, port forwarding or cloud
   relay is planned.

## Preservations

- Keyboard-only, VGA and storage firmware remain separate build targets.
- VGA firmware and the paired known-good recovery images are untouched.
- PicoCalc untouched; host tools remain optional.

## 2026-12-05 Life worker, reboot request and display slack

- `CP_LIFESTEP` (9) and `CP_LIFE_CAPS` (10) are implemented and
  host-tested against an independent reference (glider, blinker, block,
  LWSS, corner wrap, HighLife, padded stride, dense grids, malformed
  input, legacy refusal, timeout). Protocol and limits:
  [docs/COPROCESSOR.md](../../COPROCESSOR.md).
- TesseraGrid 0.4 adds `TESSERA4.BIN` with an opt-in VGA engine, a `C`/`V`
  engine indicator and automatic fallback on refusal, population mismatch
  or timeout. Model measurement: CPU 52 064 cycles versus VGA 59 165
  (+13.6%) for the 36x22 board, so no speedup is claimed.
- Ctrl+Alt+Del is latched by the keyboard host and honoured by the RIA only
  between service calls; the VGA drops stale core 1 results on
  `IPC_BOOT_START`. Compile and unit verified, **not physically verified**.
- Double-buffer swaps now need 128 bytes of slack per plane and expose
  presented/deferred counters; flicker remains uncharacterised on hardware.
- Candidates (not flashed): `gizmo_vga_gfx5`
  `0575c1dde7b3a1c7d0b8a6a8e57e3f9534a8558bac9a8ce9896668c736810f9b`,
  `gizmo_ria_coproc2`
  `b8b58abd6e617336b61f2d59993c550ec6f94e6ad5a52bd5403aa296658bc071`.
- Owner gate unchanged: no flash, reset, device access, tags or releases.
