# Active GizmoOS engineering handoff

Owner: Honey Badger Universe LLC. December 5, 2026.
The VS Code coding agent owns implementation. Do actual code and tests,
not just another plan. Work in the two workspace roots:
Gizmo-native-sdk-handoff (development/tesseragrid-native) and
TesseraGrid-GizmoOS (main). Read AGENTS.md, PROGRESS.md,
docs/MULTIMEDIA.md, docs/COPROCESSOR.md, docs/HARDWARE.md,
docs/NATIVE-ECOSYSTEM-ROADMAP.md and existing native prompts.
This handoff supersedes older milestone ordering, not safety rules.

## Baseline

GizmoOS is 16 local commits ahead of remote at handoff. Preserve them.
The independent TesseraGrid_GizmoOS repo is the canonical app source.
Retain GPLv3 and the working text 0.2 and graphical 0.3 candidates.
Pico sibling renamed TesseraGrid_PicoOS.
W65C02 is the native application CPU. RIA RP2350 Pico 2 W handles bus,
USB storage/keyboard, Wi-Fi, TLS and experimental audio on core 0.
Separate offline RIA Pico 2 build required. No RP2040 target.
VGA RP2350 Pico 2 core 0 renders; core 1 already handles acknowledged
integer multiply, floating multiply, dot product, SHA256, CRC32 and
64 KiB compute arena. Multiply was physically tested. Dedicated RIA
core 1 services and accelerated Life are NOT implemented.
Owner tested text Life 0.2; graphical 0.3 is host-model tested and on Y.
Owner reports reduced but remaining graphics flicker and nonworking
reset. Exact flashed versions and physical reset mechanism unverified.

Preserve existing recovery images and use fresh versioned build paths.
Latest compiled candidates:
- build/firmware-rp2350-vga-gfx4/gizmo_vga.uf2
  SHA256 3a0be273178952a5be8df260458669025c0551be612f45776d0d3e460ba8ab0c
- build/firmware-rp2350-ria-media4/gizmo_ria.uf2
  SHA256 e8deb22b728519a47beaff078bf81c2ee8532880601c1b932d232d1d500fd2d5
Recovery files under ~/Gizmo-recovery include media3 and gfx2/gfx3.
No automatic flashing, reset, device/serial access, removable-media
writes, configuration changes, push, release or tag. Owner approval
required separately. Never access original PICO6502 drive or PicoCalc
from this task. No secrets in source or logs. Preserve saved Wi-Fi
journal sectors, stock final flash sector and certificate validation.

## P0 — real VGA core 1 Life computation

Inspect firmware/common/coproc.{c,h}, firmware/vga/coproc_worker.c,
firmware/ria/main.c, sdk/gizmo.inc, tests/coproc_test.c,
tests/busmodel/coproc_model.py and TesseraGrid src/tessera-gfx.s.
Implement a bounded versioned Life operation and capability detection
compatible with older worker protocol. Suggested design: packed
row-major bit grid, distinct checked arena source/destination ranges,
dimensions, rule and boundary mode; bit order documented. Validate
overflow, overlap, sizes, invalid options and malformed jobs before
writing. Use existing RAM transfer services or a measured bulk protocol;
do not transmit one job per cell. Retain 65C02 engine as authoritative
fallback if capability missing or worker fails. Validate complete result
before replacing the local board; no half-applied generation, duplicate
steps or generation counter drift. Explicitly display CPU vs VGA engine.
Keep UI responsive, prevent stale replies after reset and ensure
bounded timeout/fetch behavior. Core 1 computes while core 0 manages
display. Avoid promising speedup: measure CPU cycles, UART bytes,
end-to-end latency and frame rate. Add tests against independent
reference Life: glider, oscillator, still life, spaceship, random dense
grids, fixed/wrap corners, Conway/HighLife, malformed input, timeout,
old firmware refusal, recovery and shell return. Build a new standalone
TESSERA4.BIN candidate, keep previous binaries unchanged.

## P1 — stable VGA and RIA reset

Review gfx3/gfx4 double-buffered scanout, compressed sync PIO,
DMA reload and FIFO behavior, clock dividers, bus contention, memory
budget, frame-boundary coordination and actual PIO stall telemetry.
Determine whether residual flicker is tearing, pixel drift, sync loss
or power/signal issue. Consider synchronized scanline output and
hardware-supported DMA/PIO designs; do not assume the present design
is tear-free. Avoid excessive UART round trips. Host tests plus
RP2350 build; propose hardware tests with static and dense animation.
Preserve GPIO11 input and independently verify physical pinout.
Prioritize reliable display before RGB555/sprites enhancements.

Investigate physical RUN-button vs W65C02 RESB reset using official
schematics/manual and actual board variant, not guesswork. Existing
media4/gfx4 boot-stage messages are display coordination only.
Implement bounded RIA-managed native CPU reset and reboot and
Ctrl-Alt-Del recovery, with correct bus ownership, storage/audio
cleanup, Wi-Fi restart and VGA session invalidation. No reset during
critical flash or storage writes. Test interrupted IPC, stale worker
results, repeated resets and successful recovery; do not claim
physical switch fixed from model tests alone.

## P2 — native graphical TesseraGrid and input

Improve beyond reference functionality independently. Larger board,
pattern catalog and cursor stamping, rotations/reflections, undo,
save/load and screenshot export with safe file semantics; responsive
mouse/gamepad with keyboard fallback, speed controls, original artwork.
Add HID events to RIA and documented SDK; device hotplug and bounded
queues. Test memory/resource budgets. Do not copy, translate, refactor,
disassemble into source, or import stock .rp6502 programs/assets.
Use official https://picocomputer.github.io/ and pico.html for public
hardware/API/SDK documentation and existing apps only for functional
ideas. Verify relevant URLs and pinouts. Preserve original code/license.

## P3 — ecosystem and connectivity

Use docs/NATIVE-ECOSYSTEM-ROADMAP.md and drive inventory as backlog.
Independent paint studio, fractals, affine and raycasting labs, original
arcade/puzzle games, text editor, machine monitor, BASIC and language
tools, sound sequencer, MIDI/PCM, package manager, emulator, SDK and
VS Code build/debug templates. Implement secure authorized USB/remote
console and file transfer, text browser, reliable time, persistent
settings. Retain validated TLS; no unauthenticated listener.
TesseraLink: authenticated synchronized edge exchange between
GizmoOS, Pico/OS and macOS, generation barriers and reconnect semantics.
Start with deterministic loopback tests, then physical device gates.
Explore RIA core 1 offload only after bus timing and USB ownership
are measured; no unqualified concurrent peripheral access.

## Build and evidence

Inspect current CMake cache, use installed LLVM-MOS 23.4.0 and
Arm GNU 14.3.rel1 toolchain, preserve previous build paths. Reproduce
the RP2350 flags from gfx4/media4 caches, including board/role, keyboard,
storage read-only, network client/TLS/persistence, audio, PIO profile 1,
coprocessor return and pinned trust-root header. Do not reuse cached
build directories for release candidates. Run sh tests/coproc.sh,
sh tests/ipc.sh, sh tests/vga_raster.sh, sh tests/gfx_service.sh,
sh tests/busmodel.sh and relevant network/profile tests. Build standalone
TesseraGrid using GIZMO_OS pointing to the GizmoOS workspace root,
then run both app tests and new acceleration tests. Check regressions,
build logs, size/map, picotool identity and SHA256. Verify both firmware
roles only if changed; no unnecessary RIA flash. Record results and
limitations in PROGRESS.md and project README/docs. Commit locally in
coherent batches, do not force push. Provide exact staged artifact
paths/hashes and short physical test instructions. Request owner
interaction only for a real hardware gate. Continue to next milestone
when tests pass, not just after writing a proposal.
