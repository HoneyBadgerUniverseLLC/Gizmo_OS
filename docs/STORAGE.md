# Native storage

GizmoOS accesses storage through the independent RIA firmware, not the
stock RP6502 operating environment. The normal candidate is read-only. A separate experimental build enables
a write callback; it is not qualified for use on Y.

## Layers

1. `firmware/common/fat_ro.c` — portable FAT16/FAT32 directory reader. It takes
   a sector-read callback and the medium's sector count; it lists root
   entries and reads fragmented 8.3 files. No write interface exists.
2. `firmware/ria/usb_host/storage_host.c` — TinyUSB host-mode read of LUN 0
   on the first 512-byte medium. Bounded single-sector transfers, a 750 ms
   deadline, residue/error rejection, removal handling and a media
   generation token. The static DMA buffer stays quarantined after a
   timeout until completion or removal.
3. `firmware/common/storage_service.c` — storage ABI v1. It owns the
   mounted volume, enforces a per-command sector-read budget
   (`STORAGE_MAX_SECTOR_READS` = 256, with a one-sector directory cache in
   the FAT reader), validates 8.3 names, formats
   listings and escapes file bytes. It runs from the RIA main loop, never
   from a bus callback.
4. `kernel/src/shell.s` — the 65C02 shell client (`ls`, `cat`, `stat`,
   `mount`, `df`, `pwd`). It only reads and writes the documented XRAM
   blocks through RW0 and polls the control register.

## Register-window interface

| Address | Name | Read | Write |
| --- | --- | --- | --- |
| `$FFE3` | STOR_CTL | bit 7 busy, bits 6-0 last result | command opcode `$01-$05` |

A command write is recorded by the bus callback, which immediately marks
the service busy. The RIA main loop then executes the command and replaces
the busy flag with the result. A second command while busy is ignored, so
the CPU must wait for bit 7 to clear. A build without the MSC service
answers every command with `UNSUPPORTED` (7) and clears the response
length; it never hangs.

## XRAM blocks (storage ABI v1)

| Range | Use |
| --- | --- |
| `$0000-$EFFF` | free for kernel and applications |
| `$F000-$F0FF` | request block |
| `$F100-$F1FF` | response block |
| `$F200-$FFFF` | reserved |

Request block:

| Offset | Command | Meaning |
| --- | --- | --- |
| +0 | LS, STAT, CAT | 8.3 name, ASCII, NUL terminated within 13 bytes |
| +13 | LS | first entry index, u16 little-endian |
| +13 | CAT | file offset, u32 little-endian |

Response block: `+0` is the payload length (0-255); the payload starts at
`+1`.

- `INFO` (`$01`) and `MOUNT` (`$02`) return one status line ending in CRLF,
  for example `GizmoOS storage v1.2: 5000 sectors, FAT16, mounted read-only`.
  `MOUNT` forces a fresh mount; `INFO` revalidates an existing one.
- `LS` (`$03`) returns one formatted root entry per call:
  `HELLO.TXT    700 F` or `SUBDIR       dir`, CRLF terminated. Status
  `END` (8) means the index is past the last entry. The client caps the
  walk at 512 entries.
- `STAT` (`$05`) returns `HELLO.TXT: 700 bytes, file, attr 20` or
  `SUBDIR: directory, attr 10`, CRLF terminated.
- `CAT` (`$04`) returns `u16` bytes consumed, `u8` bytes produced, then up
  to 252 escaped bytes. Printable ASCII, CR, LF and TAB pass through.
  Every other byte becomes `\xHH`. The client adds the consumed count to
  its offset and repeats until status `END`. A response always makes
  progress, so a stream terminates in a bounded number of calls.

## Results

`0` OK, `1` no media, `2` no usable FAT volume, `3` not found, `4` I/O
error, `5` out of range, `6` bad request (invalid 8.3 name), `7` not
supported, `8` end of data, `9` directory scan exceeded the per-command
read bound (try again; never reported as an I/O error), `10` the name is a
directory (list it instead of reading it).

Version 1.1 added result 9 and 1.2 added result 10. The commands, block
layout and register interface are unchanged from 1.0.

Names must be ASCII 8.3 (up to 8 characters, optional dot, up to 3
characters). Lower case is accepted and matched case-insensitively.
Wildcards, path separators and longer names are rejected.

## Media changes

The mounted volume is bound to the transport's media generation. Removing
or replacing the disk increments the generation; the next command
remounts, and any in-flight read that crosses the change fails rather than
returning bytes from the replacement disk. `INFO` and `MOUNT` report the
new state.

## Limitations

The read-only candidate has no writes. No long names, FAT12, GPT or extended
partitions, non-512-byte sectors, seek handles or filesystem repair. One
medium and one LUN. Storage v1.3 supports read-only directory traversal.

Physical status: the read-only path is qualified on the owner's machine
against a real 4 GB FAT32 drive — enumeration, mount, `ls`, `stat` on files
and directories, and `cat` of a real file, with a missing name reported as
`not found`. Keyboard and mass storage share the RIA host port without a
reported stall. Removal/reinsertion was not separately reported for that
build, and hub variants, other media and sustained operation are untested.

## Write path (experimental build, not qualified)

Writes exist end to end in a separate build and in no other:

| Piece | State |
| --- | --- |
| MSC `tuh_msc_write10`, single bounded sector | Host-tested with direction, generation, residue, timeout and removal cases |
| Service `WRITE`/`DELETE`/`RENAME` commands | Host-tested over a real FAT16 volume, including injected write failures |
| Shell `write NAME text`, `del NAME`, `ren OLD NEW` | Exercised in the 65C02 model against a writable volume |
| Physical media write | First attempt failed with I/O status; 44 root-file hashes unchanged, filesystem verification passed. Corrected allocation build not installed or physically tested. |

Build it with `GIZMO_STORAGE_WRITE=ON` (`firmware/build.sh` does this
automatically as `build/firmware-rp2350-ria-storage-write/`). In every other
build the commands answer `not supported` and the media callback is absent,
so the read-only candidate physically cannot write.

**Do not flash the write build** without owner approval and a throwaway
drive. It is the first image that can modify media.

### Write commands

| Opcode | Command | Request |
| --- | --- | --- |
| `$06` | WRITE (create) | name at +0, u16 length at +13, data at +15 (max 200 bytes) |
| `$07` | DELETE | name at +0 |
| `$08` | RENAME | old name at +0, new name at +16 |
| `$09` | READ | name at +0, u32 offset at +13; raw bytes, no escaping |

`READ` is the loader prerequisite: `CAT` escapes control bytes, which would
corrupt a binary image. Its response is `u16` bytes consumed followed by up
to 253 verbatim bytes; `END` returns a header with zero consumed. It refuses
directories and the volume label.

Responses are short confirmations (`created NAME, N bytes`, `deleted NAME`,
`renamed OLD to NEW`). New results: `11` target exists, `12` no free
cluster.

## Write layer design

`firmware/common/fat_rw.c` adds `create`, `delete` and `rename` for regular
files in the root directory. The separate experimental build connects to the MSC write transport.
The normal firmware has no write callback. Mutation remains root-only.

Policy:

- **No overwrite.** `create` fails with `EXISTS`; `rename` refuses to
  collide. A failed operation can never destroy an existing file.
- **Commit ordering.** `create` writes data clusters, then the FAT chain,
  then the directory entry; `delete` clears the entry before releasing
  clusters; `rename` patches the name in place. A crash or power loss can
  therefore only leave unreferenced clusters, never a file pointing at
  reused space and never a cross-linked chain.
- **Both FAT copies** are updated, so a mount that reads the second copy
  stays valid.
- **Bounds.** At most `FAT_RW_MAX_CLUSTERS` (256) clusters per file — 1 MiB
  with 4 KiB clusters, 128 KiB with 512-byte clusters. Allocation is a
  single bounded FAT scan; the directory slot is found before anything is
  written, so a full directory fails early.
- **Integrity check.** `fat_rw_check` counts allocated FAT entries, walks
  every file chain and compares lengths to the recorded sizes. It reports
  leaked clusters, which is what an interrupted operation leaves behind.

`sh tests/storage_host_write.sh` and `sh tests/storage_service_write.sh`
cover the transport and the ABI; `sh tests/fat_rw.sh` exercises a real FAT16
volume with two FAT copies:
create, multi-cluster create with remount, delete, rename, empty files,
duplicate refusal, bad names, directory refusal, the size bound, FAT-copy
equality, and injected failures at every write of a create and a delete.
Each failure must leave the volume mountable, existing files byte-identical
and the new file either absent or complete.

Not implemented: truncation, seek, directories, long names, FSInfo
maintenance, and any transport-level write. Filesystem repair is out of
scope.

## Tests

```sh
sh tests/fat_ro.sh              # synthetic FAT16/FAT32 fixtures
sh tests/storage_host.sh        # transport mocks and fault injection
sh tests/storage_service.sh     # storage ABI v1 over a synthetic volume
sh tests/fat_rw.sh              # create/delete/rename with fault injection
sh tests/native_host.sh         # all portable components
sh tests/busmodel.sh            # 65C02 shell transcript through the service
sh firmware/build.sh            # all firmware variants, no flashing
```

`tests/busmodel/storage_test.py` compiles the real service and FAT reader
into a host shared library and drives the actual 65C02 shell in the bus
model, so the transcript covers the register protocol, request/response
layout, listing pagination, fragmented reads, control-byte escaping, error
mapping, busy polling and media removal.

The separate keyboard-plus-MSC candidate is
`build/firmware-rp2350-ria-storage/gizmo_ria.uf2`. The keyboard-only
firmware remains a separate build. Do not flash for storage testing until
the owner authorizes a physical trial with a disposable synthetic USB
drive; no physical media has been accessed.

## Physical acceptance procedure (owner approval required)

No step may be run without owner authorization. The firmware has no write
path, but treat the drive as disposable anyway.

The keyboard-only build is already owner-confirmed on the physical machine
(`f99b6b9`). The new variable in this trial is mass storage enumerating
alongside HID on the same RIA host port: MSC initialisation, hub behaviour
and keyboard responsiveness during a read are the parts that have never
run.

1. Prepare a disposable USB drive with 512-byte logical sectors, FAT16 or
   FAT32, root-only 8.3 names: one small text file, one file large enough
   to span clusters (ideally fragmented), one empty file, and one file
   containing control bytes such as `0x01`, `0x1B`, `0x00` and `0x7F`.
   Record its contents; do not use a drive holding other data.
2. Record the SHA-256 of the known-good keyboard-only UF2 and of the
   storage candidate. Keep both available for recovery.
3. Verify identity before opening a port: exactly one USB serial device
   with VID `0x2E8A`, PID `0x4001`, serial `278C67AA194403C6`. If the match
   is missing or ambiguous, stop. Never use the CH340 adapter.
4. Enter BOOTSEL on the RIA. Use the gated helper rather than a bare
   `picotool` call:

   ```sh
   python3 tools/flash_candidate.py --candidate build/firmware-rp2350-ria-storage/gizmo_ria.uf2
   ```

   The dry run prints the candidate hash, checks the known-good keyboard
   image, reports the USB topology and refuses to continue if the RIA is
   not the only BOOTSEL device. Flashing then requires an explicit
   `--authorize <sha256>` that matches the file, so a stale image cannot be
   written by accident. Disconnect the Mac USB data cable before booting
   the host build.
5. Connect the keyboard, hub and drive to the RIA host port and power the
   machine through its documented supply.
6. At `gizmo> ` run `version`, `mount`, `df`, `pwd`, `ls`, `stat NAME`,
   `cat NAME` for the text, empty and control-byte files, then remove the
   drive and run `ls` (expect `ls: no USB media`). Reinsert it and run `ls`
   again. Type part of a command while a listing runs to check keyboard
   echo. Report the exact transcript, drive model, FAT type and any error.
7. Recovery: power off, enter BOOTSEL, and reflash the known-good
   keyboard-only UF2 with verification. Do not flash the VGA and do not use
   the CH340 port.
8. Physical storage support is not claimed until an authorized trial
   records these results. This procedure does not qualify hubs, removal
   timing, sustained reads or writes.

## Storage v1.3: directories and paths

Y is the dedicated GizmoOS media. Use the organized APPS, GAMES, LANG,
UTILS, SYSTEM, PROGRAMS, DATA, DOCS and PACKAGES directories. LEGACY
contains earlier-platform examples and assets, not native packages.
The root executable copies remain for earlier firmware and the starter
menu/inventory; they must not be removed before hardware qualification
and menu migration.

Commands: `cd DIR`, `cd ..`, `cd /`, `pwd`, `ls`,
`run /LANG/EHBASIC.BIN`, `cat /DOCS/README.TXT`, and `stat PATH`.
Paths use case-insensitive 8.3 components, slash separators, up to four
directory levels and 63 bytes including separators (the shell line
limit is 63 including the command). A failed CD leaves cwd unchanged.
MOUNT and media removal/replacement reset cwd to root. LS lists cwd.
New path requests use XRAM request offset +32, NUL terminated in 64 bytes;
file offsets remain at +13. Opcodes 10=CD, 11=PWD, 12=PATH_STAT,
13=PATH_CAT, 14=PATH_READ. Old STAT/CAT/READ opcodes remain root-only.
The experimental writer refuses operations outside root; no directory
creation or mutation is exposed. The app menu still assumes root, so
return to root before using it.

Host tests cover FAT16/FAT32 fragmented subdirectories, nested shell
navigation, relative and absolute paths, execution from a directory,
failed CD preserving cwd, and reset after remount or media change.
Hardware qualification is pending.

### Read-only sector cache

The RIA storage service retains eight 512-byte sectors (4 KiB of RIA RAM).
Cache entries are invalidated at mount, media generation change, removal,
and transfer failure. A hit consumes no USB read budget. The cache is
excluded from writable builds. On a synthetic fragmented 10,376-byte
application, the same service test reads 25 sectors with caching versus 483
without it. This is a transfer count, not a measured hardware speedup.
