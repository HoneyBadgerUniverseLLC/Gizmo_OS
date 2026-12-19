# Honey Badger BASIC provenance and dependency ledger (HBB01-HBB03)

Audited 2026-12-07 on branch `hbbasic-local-development`. Scope: the
Microsoft BASIC 6502 v1.1 snapshot in [upstream/](upstream/), every tracked
reference to the retired EhBASIC port, the RP6502 BASIC reference, and the
HBB02 assembler conversion. No hardware was used. The converted source
assembles and links, but it is not yet a GizmoOS console port or a runnable
device image.

## Verified upstream

| Item | Value |
| --- | --- |
| Repository | https://github.com/microsoft/BASIC-M6502 |
| Commit | `7460af2c03ae19c0e60ff327489229d2005b9357` (2025-09-03T18:39:32Z, "touch", `verified: true`) |
| Commit tree | `02f3be6f17d45b9fef345eceb29969800b2c407c` |
| Source file | `m6502.asm`, blob `51c07c918deb2c9ff2c13c6c472d1a5826be6a9e`, 161,684 bytes, 6,954 lines |
| Source SHA-256 | `8f9e48dcae34eefce0462f1e7c4379dfe2c8aa98c0b772041d9989b40bcbff3b` |
| License file | `LICENSE`, blob `cfb1aba89130ba02027a6d1be0903d658c5592af`, 1,138 bytes |
| License SHA-256 | `561ee3b30fa5ad0b65e542e85212960769eb9b26d68dca285b739486fa2ce10a` |
| License | MIT, "Copyright (c) Microsoft Corporation." |

Evidence:

- `git hash-object upstream/m6502.asm upstream/LICENSE` returns the pinned
  blob hashes, so the tracked bytes are exactly the blob content they name.
- A read-only, authenticated GitHub API query (`gh api`) of the public
  repository returns commit `7460af2c…`, its tree
  `02f3be6f…`, and the same two blob hashes and sizes at that tree. The
  repository reports its license as `MIT`.
- `m6502.asm` on the repository's current `main` is still blob `51c07c91…`,
  so this pin matches current upstream content.
- The tracked source is the original Microsoft text: the header reads
  `TITLE BASIC M6502 8K VER 1.1 BY MICRO-SOFT`, and no platform adaptation
  has been applied to it.

The pinned tree also contains `.gitignore`, `README.md` and `SECURITY.md`.
Only the source and license are imported; the other files are neither code
nor attribution requirements. `upstream/` is kept unmodified.

Distribution obligation: every source and binary distribution of Honey
Badger BASIC must include the Microsoft copyright line and the complete MIT
permission notice. Do not edit `upstream/LICENSE`.

## RP6502 BASIC reference (inspection only)

- Local checkout: `~/Gizmo-upstream/hbbasic-work/rp-msbasic`, origin
  `https://github.com/picocomputer/msbasic.git`, HEAD `d09cba2`
  ("versioned releases"), clean.
- Its README states that the original source is `microsoft/BASIC-M6502` and
  the cc65 port is `mist64/msbasic`.
- That checkout contains no `LICENSE` file, so the port's terms are not
  verified. No code, text or binary from it is used in this port.
- [tools/rp6502.cmake](../../tools/rp6502.cmake) can download release ZIPs of
  `picocomputer/msbasic` for `rp6502_basic` CMake targets. This project
  defines no `rp6502_basic` target, so the active build fetches no BASIC
  binary. It is a legacy SDK capability, not a dependency; enabling it later
  requires a license and provenance check first.

## Dependency ledger

| Dependency | Pin | License | Used by | Status |
| --- | --- | --- | --- | --- |
| Microsoft BASIC 6502 v1.1 source and license | commit `7460af2c…` | MIT, (c) Microsoft Corporation | `ports/msbasic/upstream/` | Verified, imported unmodified |
| cc65 `ca65`/`ld65` | commit `5552824…` (`V2.19` tag; tools report `V2.18 - Git 5552824`) | zlib | HBB02 assembler conversion | Used; conversion, assembly and link verified |
| M6502 universal-file semantics | `labomb/Assemble-6502-BASIC-On-TOPS-10` commit `a283f23…`, `op6502.mac` SHA-256 `829909a2…` | MIT, (c) Scott LaBombard | HBB02 reference only | Read for macro semantics; no code copied |
| RP6502 SDK CMake tooling (`tools/rp6502.cmake`, `rp6502.py`, `cc65-*.cmake`) | worktree files | BSD-3-Clause, (c) 2026 Rumbledethumps | legacy host tooling | Pre-existing, unchanged; recorded in [docs/PROVENANCE.md](../../docs/PROVENANCE.md) |
| `picocomputer/msbasic` | `d09cba2` | none present in checkout | none | Inspected only, not used |
| EhBASIC 2.22p5 port | retired | n/a | none | Removed; residual references audited |

## M6502 macro-library reference

The pinned Microsoft source starts with `SEARCH M6502`, which asks MACRO-10
for a universal file that is not part of the Microsoft repository. The
macros used by the source (`LDAI`, `LDYI`, `LDADY`, `STADY`, `CMPDY`,
`ADCDY`, `SBCDY`, `XWD`, `ADR`, `DC`, `DT`, `BLOCK`, ...) are therefore not
defined in `upstream/m6502.asm`.

For HBB02 their documented meanings were checked against Scott LaBombard's
public reconstruction,
`https://github.com/labomb/Assemble-6502-BASIC-On-TOPS-10`, commit
`a283f235b820a78706af0d7c2a29d2d7da5ba615` (MIT, (c) Scott LaBombard),
file `op6502.mac`, SHA-256
`829909a22f9158ea5021052e61c9acddbf058b58ccda8368be794cdc40064b7b`.
No text from that file is copied. [tools/m6502_to_ca65.py](tools/m6502_to_ca65.py)
implements the same small operations independently as direct ca65
instructions and data directives, and the result is checked by assembling
the complete source.

The converter also reproduces two MACRO-10 behaviours the source depends
on: six significant characters in symbol names (`RESTORE` resolves to the
`RESTOR` label) and the `RADIX 8`/`RADIX 10` changes around the math
package.

## HBB02 conversion result

`tools/m6502_to_ca65.py` converts the immutable upstream source to ca65
assembly with the KIM (`REALIO=1`) configuration. `build.sh` runs the
converter, `ca65 --cpu 6502` and `ld65` with [linker.cfg](linker.cfg).
Evidence from a clean run on 2026-12-07:

- `sh ports/msbasic/build.sh` exits 0 with no assembler or linker warnings.
- Generated `m6502.s`: 5,309 lines, no `.if` fallbacks; SHA-256
  `b64682dcf54ec3b3e7c44000723d8a0afbfd4986ec3fa09dd5f0624fd51a0ce4`.
- Linked image `m6502.bin`: 65,536 bytes (filled), SHA-256
  `09c33262e7b868468a35470b97318c4512934d64a3dc0225c7260169ae4f1037`.
- Layout: zero page `$0000-$00DF`, page-1 buffer `$00FF-$010F`, code
  `$2000-$4061`; the reset jump at `$0000` targets `INIT` at `$3E90`.
- The generated source and linked image hashes are stable across repeated
  builds. ca65 object files embed the source timestamp, so the object hash
  is not used as an artifact fingerprint.
- `python3 ports/msbasic/tests/converter_test.py`: 11 tests pass (fixture
  conversion, determinism, and full-source conversion).

Not yet done: the GizmoOS console/loader adapter, byte-for-byte comparison
against a historical KIM or Apple image, emulator execution, and any
hardware qualification.

## HBB03 Gizmo/OS layout profile

The Gizmo/OS map and ABI are documented in [MEMORY-MAP.md](MEMORY-MAP.md),
derived from the kernel linker script and reset/shell sources, the SDK
linker script and BRK header, and the host CPU/memory model. The profile
keeps kernel zero page `$00-$1F`, stack page `$0100-$01FF`, kernel
`$0200-$1FFF` and the RIA window `$FFE0-$FFFF` untouched. It relocates
BASIC zero page to `$20-$FF`, moves the line buffers to `$4080`, starts
BASIC program storage at `$4100`, and fixes `MEMSIZ/FRETOP` at `$FF00`
instead of scanning into the RIA window.

`sh build-gizmo.sh` converts, assembles and links this profile and runs
`tools/check_layout.py` against the linker map. The KIM baseline remains
the default `build.sh`; after the zero-page alias fix it reproduces source
SHA-256 `b64682dc…` and image SHA-256 `09c33262…`. The Gizmo profile
source hash is `be6b1852…` and its image hash is `5ed8c20b…`; both are
filled 65,536-byte memory images. These were static layout results only:
at HBB03 the profile still contained KIM console hooks and KIM
initialization prompts, so it was not runnable until HBB04. The HBB04
section below records the current addresses and hashes.

## Retired EhBASIC references

Audited with `git grep -n -i ehbasic` over tracked files, plus searches of
the build, CI, test and editor scripts. There is no remaining source, binary,
test path or CMake target.

| Location | Reference | Disposition |
| --- | --- | --- |
| `PROGRESS.md` (expanded-memory and coprocessor sections) | historical build and hardware records | retained as history; no code or build rule |
| `README.md` | states the EhBASIC port is retired | retained; accurate |
| `docs/LEGACY-PORTS.md` | inventory of the original drive | retained; historical |
| `docs/STORAGE.md` | `run /LANG/EHBASIC.BIN` command example | corrected to a neutral path; the binary is not part of this branch |
| `tests/storage_service_test.c` | "EhBASIC-sized" comment | reworded to a neutral size; test behavior unchanged |
| `.github/workflows/host-check.yml` | none | audited; no EhBASIC step |
| `CMakeLists.txt`, `CMakePresets.json`, `tests/*.sh`, `tests/*.py`, `.vscode/` | none | audited; no EhBASIC or BASIC target |

## Gate

HBB01 gate: **PASS**. Only verified, permissively licensed code is present.
No unverified third-party code or binary is imported or reachable from the
active build.

Limitations at the HBB01 gate: the remote check used the public GitHub API
for the pin (read-only, authenticated); no separate upstream clone is
retained locally. Assembler conversion, build and execution had not started
at that point. Current conversion, host-model and hardware-status evidence
is recorded below and in [PROGRESS.md](PROGRESS.md).

## HBB04 Gizmo/OS console adapter

The Gizmo profile now replaces the KIM console hooks with the verified
kernel ABI. `OUTCH`, `CZGETL`, `ISCNTC` and the hard-coded KIM input call
are rewritten to `GZOUT`, `GZGET`, `GZSCN` and `GZGET`. `GZOUT` uses the
`PUTCHAR` BRK call and preserves `A/X/Y`; `GZGET` uses `GETCHAR` after
answering the two KIM initialization prompts with CR; `GZSCN` polls the
console ready bit, parks a non-Ctrl-C byte in a one-byte pushback, and
sends Ctrl-C to `GZEXIT`. `GZEXIT` restores the shell return address and
`SP`, sets `A=0`, and returns with `RTS`.

Layout after HBB04: `HBBENTRY` `$2000-$2017`, `HBBCODE`
`$2020-$40FA`, `HBBP1` `$4100-$4110`, BASIC program storage from
`$4120`, and `MEMSIZ/FRETOP = $FF00`. `sh build-gizmo.sh` exits 0 and
`tools/check_layout.py` reports no overlap with kernel, stack, zero page
or RIA. Generated source 5,399 lines, SHA-256
`c1e0715dedebe6fb56bc8891ef0d4f8ce5e8b9b63927a149a10c767f01869836`;
filled image 65,536 bytes, SHA-256
`6e8aec0318d5a8894edecc884516be1330f7173f29486c1fbc481567aa50e575`.
Two consecutive builds produced identical hashes. The Gizmo converter
fixes character literals inside `RADIX 8` regions (`FOUT`'s leading space
now assembles as `$20`, not `$1A`); the KIM baseline keeps its historical
output so its hashes remain unchanged. The checked map is
[baseline/m6502-gizmo.map](baseline/m6502-gizmo.map) and the hashes are
in [baseline/SHA256SUMS](baseline/SHA256SUMS).

`python3 tests/gizmo_console_test.py` passes in the host 65C02 bus model:
the image prints the KIM banner and `OK`, evaluates `PRINT 1+1` to `2`,
and returns to the caller after Ctrl-C. Minimum app `SP` was `$E4`,
212 bytes above the `$0110` syscall limit. The official RP6502 emulator
binary is not installed locally, so no emulator run was performed. No
physical hardware was used. The KIM baseline is unchanged: source
`b64682dc…`, image `09c33262…`.

## HBB05-HBB09 native package, safety and math

The Gizmo profile now builds a shell-format `HBBASIC.BIN` from the linked
image. The package is the `$2000-$4810` slice, 10,257 bytes, SHA-256
`785eb7935a3e71d6cb8e3a48db347fc0732d3a4c9428bdd8b876684e9dd092d9`.
`tests/loader_test.py` runs it through the real shell FAT/storage model,
returns to `gizmo> ` with the shell stack restored, and confirms the shell
still works.

The KIM cassette LOAD/SAVE block no longer exists in the Gizmo image. The
converter replaces it with `GZUNSUP`, which prints `?UNSUPPORTED` and
returns to `READY`; the old KIM zero-page writes and `$1800`/`$1873`
jumps are absent. The Gizmo profile uses `KIMROM=0` to include the MIT
source SIN/COS/TAN/ATN routines and `LNGERR=1` for full error strings.
`GZOUT` masks the 7th bit because the Microsoft error table sets the high
bit on the last character.

Layout after HBB09: `HBBENTRY` `$2000-$201C`, `HBBCODE`
`$2020-$4500`, `HBBP1` `$4800-$4810`, BASIC program storage from `$4820`,
and `MEMSIZ/FRETOP = $FF00`. Generated source 5,878 lines, SHA-256
`1efd891d76f85d73f43a843f3a6c54856b97279035576039517bbd03d54224ff`;
filled image 65,536 bytes, SHA-256
`c8da8443869f0db60c18d27d5b45743e4dc32a2a78f89f5a0d1d3bed3247989b`.
The checked map and hashes are in [baseline/](baseline/).

Host-model language tests cover arithmetic/floats, strings, arrays,
FOR/NEXT, GOTO/GOSUB, INPUT, errors/recovery, math domains, IF/THEN/ELSE, DO/LOOP,
INC/DEC/SWAP and safe return.
The official RP6502 emulator is not installed and no physical hardware was
used. Native filesystem I/O, graphics/sound and low-level extensions are
explicitly deferred in
[FEATURES.md](FEATURES.md); the KIM baseline remains
`b64682dc…`/`09c33262…`.
