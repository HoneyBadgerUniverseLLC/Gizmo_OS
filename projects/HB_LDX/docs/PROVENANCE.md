# Provenance
Hardware reference: https://www.sunrise-ev.com/photos/6502/badge-manual.pdf (memory mapping, I/O, serial and schematic). Use documented electrical behavior, not original firmware source.
The original Badge firmware and EhBASIC have noncommercial restrictions. Do not import, adapt, bundle or relicense them. The physical original EPROM must remain untouched.
Candidate HBU sources (read-only, verify exact commits and all grants before porting):
- Neo_OS b56417d: apps/pilot.asm and apps/tessera.asm; check apps/NOTICE.md and per-file grants.
- HB_PILOT 15e5b53: native ports/gizmo/pilot.s, legacy MIT and GPL grants.
- TesseraGrid_KIMUno 65338d9: compact assembly implementation with MIT grant.
- Gizmo-HBBASIC 773a1f3: HB BASIC port of Microsoft BASIC; audit upstream and modifications before reuse; do not confuse with EhBASIC.
- NeoOS-for-Mac 60f327a: native emulator core candidate, GPLv3; do not disturb active work.
- py65 1.2.0 can serve as optional independent test oracle; preserve dependency notices.
James authorized GPLv3 for the project formerly named HB_BADGE on 2026-12-19; new source is GPL-3.0-only. Existing independent grants and notices will be retained. Original Badge firmware is not distributed. The TesseraGrid_KIMUno engine (65338d9bf4a7c5d05080257eb8039d6c8d9b2ada, src/tessera.asm) is now adapted in firmware/apps/tessera.s; its MIT notice is preserved in firmware/apps/LICENSE-TESSERAGRID-MIT. Only the platform-independent engine and pattern data were reused, with a LDX-specific terminal adapter. py65 remains a separately installed development dependency.

Migrated from the historical standalone HB_BADGE repository, with its original development history preserved by git subtree; the source of truth is now Gizmo_OS/projects/HB_LDX. Renamed to HB LDX on 2026-12-24 to distinguish the independent HBU software from Lee Hart and Daryl Rictor’s original 6502 Badge project. The original hardware reference and license restrictions are unchanged.

The new native/cpu.c and hb_ldx/native.py were independently authored for HB LDX under GPL-3.0-only. py65 is not linked to this native core; it remains a separate reference test dependency.

HB PILOT: adapted from Neo_OS commit b56417d327e380cf733d9a7b4e1ff30c43cf50be, apps/pilot.asm. Preserved GPLv3 and the original legacy license and port notices in firmware/apps/LICENSE-PILOT-LEGACY and firmware/apps/NOTICE-NEO-PORTS.md. The LDX-specific serial adapter and RAM layout are new; Neo/OS hardware console code was not copied.

HB BASIC: adapted from Gizmo-HBBASIC commit 773a1f38870224ffb5ec3b75fea627dc11b0674d.
The immutable Microsoft BASIC M6502 v1.1 source and original MIT license
match upstream commit 7460af2c03ae19c0e60ff327489229d2005b9357. The existing
GPLv3 converter and language overlays are shared with the LDX profile;
the ROM-to-RAM loader and serial adapter are independently authored. See
firmware/apps/basic/README.md, upstream/LICENSE and UPSTREAM-PROVENANCE.md.
No original Badge firmware, EhBASIC or unlicensed RP6502 port was used.
