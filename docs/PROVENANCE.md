# Foundation provenance
- HB_Project_Template: 2c6bfec26bcf6475d3b6e77a7654f7c899c9c0c9
- RP6502 SDK template: f25152af0a298e14afe9bfb81e5eb67b6837e8da
- RP6502 tooling bootstrap source: abcafb7a057a26e68fb4bfdb59e60b0f5d8b9867
- LLVM-MOS SDK target version: v23.4.0
Upstream tools retain upstream licensing. Review dependency and asset notices before redistribution.

## Hardware reference (2026-12-04)

GizmoOS implements against the physical Picocomputer 6502. The electrical
and functional reference is Rumbledethumps' public RP6502 project, pinned to
commit `f33e5f9db8ead0920f86a4be01ab00c0e2a91a42` (main, 2026-12-02, release
v0.45 line). It is used for pin maps, timing and interface semantics. GizmoOS
is an independent implementation, with the RP6502-derived PIO and copied
SDK tooling documented below. The pin map and register window are
recorded in [HARDWARE.md](HARDWARE.md).

The physical board's RIA/VGA MCU models are not yet confirmed. The official
v0.45 firmware is RP2350-only and the recorded baseline observes connected
Wi-Fi, so GizmoOS builds firmware for both RP2040 (`pico`) and RP2350
(`pico2_w` RIA / `pico2` VGA) revisions and flashes neither until the board
is confirmed and recovery is verified.

## PIO bus program derivation

[firmware/ria/bus.pio](../firmware/ria/bus.pio) implements the electrical
interface the 65C02 bus requires — data-bus direction gating, read serving
and write capture. The pin assignments, phase relationships and the
direction-gate structure (release while parked, drive only during a window
read while PHI2 is high) are derived from Rumbledethumps' RP6502 host PIO
programs (`src/host/pico/ria/*.pio`, BSD-3-Clause, (c) 2026 Rumbledethumps,
pinned at `f33e5f9db8ead0920f86a4be01ab00c0e2a91a42`). The register-window
logic, poll-served read path and all surrounding firmware are independent
GizmoOS work. This derivation is recorded so the applicable BSD-3-Clause
notice is retained in [LICENSE-RP6502-BSD-3-Clause](../LICENSE-RP6502-BSD-3-Clause).

## Licensing scope

Original Gizmo/OS code, including its native SDK, is licensed under
[GPL-3.0-only](../LICENSE), except where a separate license applies.

The independently authored TesseraGrid application source in
[`apps/native/tessera.s`](../apps/native/tessera.s) and
[`apps/native/tessera-gfx.s`](../apps/native/tessera-gfx.s) is also available
under [MIT](../apps/native/LICENSE-TESSERAGRID-MIT), consistent with the
[TesseraGrid for Gizmo/OS notice](https://github.com/HoneyBadgerUniverseLLC/TesseraGrid_GizmoOS/blob/main/NOTICE.md)
of December 16, 2026. Existing GPLv3 grants for previously distributed
revisions and binaries remain valid. The MIT grant covers the original
application source only; it does not relicense the Gizmo/OS SDK, firmware,
third-party material or combined binaries. Preserve applicable notices and
source obligations when redistributing combined builds.

## Upstream license audit (Phase 01, with current licensing clarification)

| Component | License | Source |
| --- | --- | --- |
| RP6502 SDK tooling (tools/rp6502.cmake, rp6502.py, cc65-*.cmake) | BSD-3-Clause, (c) 2026 Rumbledethumps; `rp6502.py` also carries an Unlicense SPDX notice | [Pinned upstream license](../LICENSE-RP6502-BSD-3-Clause) and original file notices |
| RP6502 emulator 0.44 (historical audit; current build pins 0.45) | BSD-3-Clause, plus zlib (chips/sokol), MIT (Dear ImGui, nlohmann/json), Apache (cppdap), Apache (LLVM) components | emulator --credits |
| LLVM-MOS SDK v23.4.0 | Apache-2.0 with LLVM Exceptions | llvm-mos/llvm-mos-sdk LICENSE |
| HB_Project_Template | No license file at pinned revision; template permissions remain a separate maintainer confirmation item | private Honey Badger Universe LLC repository |

The cc65 toolchain files in tools/ are part of the RP6502 SDK template and
are unused while LLVM_MOS_PLATFORM is set; they remain for template parity.

The experimental [EhBASIC port](../ports/ehbasic/README.md) on this branch
uses a separate local upstream checkout. Its interpreter and compiled
derivatives remain local pending redistribution review; no GPL or MIT grant
is asserted for the upstream interpreter. Before distributing binaries,
review the actual dependency versions and notices, including emulator 0.45
and the Pico SDK, TinyUSB, lwIP, CYW43 and mbedTLS firmware dependencies.

## Independent VGA diagnostic renderer

The ASCII bitmap table in `firmware/common/fonts/font8x8_basic.h` is
Daniel Hepper's public-domain font8x8, pinned at
`8e279d2d864e79128e96188a6b9526cfa3fbfef9`,
https://github.com/dhepper/font8x8. The original author and public-domain
notice are retained; the array declaration is changed to static const
uint8_t. The raster, PIO and DMA implementation is GizmoOS code. The
pinned RP6502 pixel-format and UART definitions were consulted as
electrical references: RGB bits 0-4, 6-10, 11-15 map from GPIO6; bit 5
(GPIO11) is the alpha hole and must not be driven.

## Shared Honey Badger boot artwork

The VGA splash uses the approved cosmic Honey Badger bitmap and 48-color
palette from the Honey Badger Universe LLC Pico/OS repository,
commit 68740ce03c0cad6cb9f8afd93f01fd9927e4dc00,
picocalc/src/boot_art.h, SHA256
7ac43942f7a3ee9a9582a461bfc4bf3e5b7e046b8a39e989f10910c8c8516189.
The header is copied unchanged, including the original credit. Both
projects use GPLv3. GizmoOS renders that artwork using spatial dithering
and its own title and status band.
