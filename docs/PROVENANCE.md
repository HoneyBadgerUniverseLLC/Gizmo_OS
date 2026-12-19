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
Do not publish until license and source provenance are reviewed. No assumed license grant for HB_BADGE itself until decision recorded.
