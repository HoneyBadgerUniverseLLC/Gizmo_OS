# Foundation provenance
- HB_Project_Template: 2c6bfec26bcf6475d3b6e77a7654f7c899c9c0c9
- RP6502 SDK template: f25152af0a298e14afe9bfb81e5eb67b6837e8da
- RP6502 tooling bootstrap source: abcafb7a057a26e68fb4bfdb59e60b0f5d8b9867
- LLVM-MOS SDK target version: v23.4.0
Upstream tools retain upstream licensing. Review before publication.

## Upstream license audit (Phase 01)
Audited without changing the project license, which remains proposed
GPL-3.0-only for original Gizmo OS code pending maintainer confirmation.

| Component | License | Source |
| --- | --- | --- |
| RP6502 SDK (tools/rp6502.cmake, rp6502.py, cc65-*.cmake) | BSD-3-Clause, (c) 2026 Rumbledethumps | picocomputer/rp6502 LICENSE |
| RP6502 emulator 0.44 | BSD-3-Clause, plus zlib (chips/sokol), MIT (Dear ImGui, nlohmann/json), Apache (cppdap), Apache (LLVM) components | emulator --credits |
| LLVM-MOS SDK v23.4.0 | Apache-2.0 with LLVM Exceptions | llvm-mos/llvm-mos-sdk LICENSE |
| HB_Project_Template | license pending maintainer confirmation | private Honey Badger Universe LLC repository |

The cc65 toolchain files in tools/ are part of the RP6502 SDK template and
are unused while LLVM_MOS_PLATFORM is set; they remain for template parity.
