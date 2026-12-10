# Gizmo OS development handoff
2026-12-02: Existing macOS workspace has uncommitted shell/platform/architecture changes; nested TesseraGridPico checkout is separate and must not be included in Gizmo commits. Historical qualification reports host/native/emulator success, but latest dirty worktree has not been revalidated. Physical execution remains unverified in the current qualification record. Start with docs/ai-prompts/00-KICKOFF.md. Hardware execution and publication require explicit approval.

## 2026-12-04 full-system kickoff — increment 0 evidence

Authoritative mandate: docs/ai-prompts/FULL-SYSTEM-KICKOFF.md. Working branch
`development/full-system`. No physical flashing performed; no stock firmware
touched.

- Hardware identity re-verified (read-only `ioreg`): `RP6502 Console`,
  VID `0x2E8A`, PID `0x4001`, serial `278C67AA194403C6`, `bcdDevice 0x0100`,
  vendor string `Raspberry Pi`, on `/dev/cu.usbmodem113201`, port free.
- Recorded the RP6502 electrical reference in [docs/HARDWARE.md](docs/HARDWARE.md)
  from the public RP6502 repo pinned at `f33e5f9db8ead0920f86a4be01ab00c0e2a91a42`
  (v0.45 line): RIA/VGA pin maps, register window `$FFE0-$FFFF`, memory-loading
  and reset/timing notes. RIA/VGA MCU models are flagged as unconfirmed.
- Made firmware buildable per board revision: [firmware/CMakeLists.txt](firmware/CMakeLists.txt)
  takes `GIZMO_ROLE` and `GIZMO_MCU`; [firmware/build.sh](firmware/build.sh)
  builds both roles. Verified with the Arm GNU 14.3 toolchain and Pico SDK 2.3.1:
  - `sh firmware/build.sh rp2350` -> RIA `pico2_w`, VGA `pico2`; PASS
  - `sh firmware/build.sh rp2040` -> RIA/VGA `pico`; PASS
  - `picotool info` confirms each RP2350 UF2 is `rp2350-arm-s`, image type
    ARM Secure, board as configured. UF2s are bench-only diagnostics, not
    bootable OS images.
- Bench firmware scope unchanged: dual-core FIFO exchange over USB stdio only.
  No 65C02 bus, VGA, storage, audio or GPIO is driven.

## 2026-12-04 full-system kickoff — increment 1: host bus model

- Added a host bus model of the RP6502: [tests/busmodel/machine.py](tests/busmodel/machine.py)
  models 64 KiB SRAM ($0000-$FEFF) plus the RIA register window ($FFE0-$FFFF),
  including the RIA-provided NMI/RESET/IRQ vectors and the RW0/RW1 XRAM
  windows, XSTACK and IRQ acknowledge semantics. [tests/busmodel/cpu6502.py](tests/busmodel/cpu6502.py)
  is a minimal 65C02 core (legal opcodes only).
- [tests/busmodel/boot_test.py](tests/busmodel/boot_test.py) boots the native
  kernel image in the model and asserts the serial banner is produced through
  the RIA console window with no stock firmware or emulator.
- [tests/busmodel/ria_test.py](tests/busmodel/ria_test.py) unit-tests the RIA
  window model (XRAM windows and signed step, XSTACK LIFO, IRQ read-ack).
- Evidence: `sh tests/busmodel.sh` -> kernel build OK, 4/4 RIA model tests
  PASS, boot test PASS (`GizmoOS native kernel\r\n`, idle at $0216).

## 2026-12-04 full-system kickoff — increment 2: RIA firmware core

- Added the hardware-independent RIA core [firmware/common/ria_core.h](firmware/common/ria_core.h)
  and [firmware/common/ria_core.c](firmware/common/ria_core.c): the register
  window the 65C02 sees at $FFE0-$FFFF, bounded TX/RX FIFOs, RW0/RW1 XRAM
  windows, XSTACK, IRQ latch, and the safe-startup state machine (high
  impedance -> bus ready -> memory load + verify -> vector -> release reset).
- The same core now compiles into all four firmware variants (RIA/VGA on
  `pico2_w`, `pico2`, `pico`) and is host-tested unchanged via
  [tests/ria_core_test.c](tests/ria_core_test.c) / [tests/ria_core.sh](tests/ria_core.sh).
- Evidence: `sh tests/ria_core.sh` -> 5/5 PASS (safe state, register window,
  FIFO bounds, memory load/release ordering, verify rejects mismatch);
  `sh firmware/build.sh rp2350` and `rp2040` both build clean.

## 2026-12-04 full-system kickoff — increment 3: native console round trip

- Extended [kernel/src/reset.s](kernel/src/reset.s) from a banner-only loop
  to a poll loop that reads RX and echoes each byte back on TX with CR-to-CRLF
  translation, proving both directions of the console ABI through the RIA
  window.
- [tests/busmodel/boot_test.py](tests/busmodel/boot_test.py) now feeds
  `hello\r` after the banner and asserts the kernel echoes `hello\r\n`.
- Added the RIA console task [firmware/common/ria_console.c](firmware/common/ria_console.c)
  (hardware-independent TX-drain / RX-fill bridge), host-tested in
  [tests/ria_console_test.c](tests/ria_console_test.c) and compiled into the
  RIA firmware.
- Evidence: `sh tests/busmodel.sh` -> kernel build OK, 4/4 RIA model tests
  PASS, boot + echo round trip PASS; `sh tests/ria_core.sh` -> 8/8 PASS;
  `sh firmware/build.sh rp2350` builds clean with the console task included.

## 2026-12-04 full-system kickoff — increment 4: PHI2 and safe bus startup

- Added the free-running PHI2 clock PIO program [firmware/ria/phi2.pio](firmware/ria/phi2.pio)
  (16 high + 16 low PIO cycles, 1:32 6502-to-RP2350 ratio) and the
  hardware-independent divider math [firmware/ria/phi2.c](firmware/ria/phi2.c),
  host-tested in [tests/phi2_test.c](tests/phi2_test.c).
- Added [firmware/ria/bus.c](firmware/ria/bus.c): safe startup keeps RESB low
  and every other bus line high impedance, starts PHI2 only after the board
  is verified, and gates RESB release. The read/write PIO machines are the
  next increment.
- Evidence: `sh tests/phi2.sh` -> PASS; `pico_generate_pio_header` assembles
  phi2.pio; RIA firmware builds clean on `pico2_w` and `pico` with the bus
  layer and PIO program included.

## 2026-12-04 full-system kickoff — increment 5: bus write capture + decode

- Added the write-capture PIO machine [firmware/ria/bus.pio](firmware/ria/bus.pio)
  (samples the 32-bit pin word after PHI2 falls) and the pure decode layer
  [firmware/ria/bus_decode.c](firmware/ria/bus_decode.c) that unpacks
  CS/RWB/D0-D7/A0-A4 from the captured word, host-tested in
  [tests/bus_decode_test.c](tests/bus_decode_test.c).
- [firmware/ria/bus.c](firmware/ria/bus.c) now starts the write-capture SM and
  polls captured words. The read-serve and data-direction machines, plus the
  memory-load action loop, are the next increment.
- Evidence: `sh tests/bus_decode.sh` -> PASS; RIA firmware builds clean on
  `pico2_w` with the write-capture PIO and decode layer included.

## 2026-12-04 full-system kickoff — increment 6: boot orchestrator

- Added the hardware-independent boot sequence [firmware/common/boot.c](firmware/common/boot.c):
  high impedance + RESB low, wait for board verification, write the kernel
  image and verify each byte by read-back, record memory loaded, program the
  reset vector, release reset, run. Single-step per main-loop pass so USB and
  console stay responsive.
- Added `ria_core_memory_loaded()` to [firmware/common/ria_core.c](firmware/common/ria_core.c)
  so the chunked boot loader can commit its verified load to the core's
  startup gate.
- Host-tested in [tests/boot_test.c](tests/boot_test.c) / [tests/boot.sh](tests/boot.sh):
  happy path, waits-for-verification, and verify-failure-stops-boot (CPU never
  starts on bad memory).
- Evidence: `sh tests/boot.sh` -> 3/3 PASS; `sh tests/ria_core.sh` -> still
  8/8 PASS; RIA firmware builds clean on `pico2_w` and `pico` with boot.c
  compiled in.

## 2026-12-04 full-system kickoff — increment 7: native system-call ABI

- Replaced the kernel's direct register polling with a versioned BRK
  dispatcher in [kernel/src/reset.s](kernel/src/reset.s): `BRK` with the call
  number in A, args in X/Y, results in A (and X for 16-bit). It distinguishes
  BRK from hardware IRQ by the B flag in the stacked processor status.
- ABI v1 calls: `GET_VERSION` (0x01 -> X:A=0x0100), `PUTCHAR` (0x02),
  `GETCHAR` (0x03), unknown -> 0xFF. The echo loop now runs entirely through
  `GETCHAR`/`PUTCHAR`.
- Fixed the CPU model to encode `BRK` as LLVM-MOS does (one byte, no
  signature) and to restore P exactly on `RTI`. Added
  [tests/busmodel/syscall_test.py](tests/busmodel/syscall_test.py), a
  hand-assembled 65C02 program that exercises the whole ABI v1 surface —
  `GET_VERSION` (X:A=0x0100), `PUTCHAR` (`'Z'` on the console) and an
  unknown call (`A=0xFF`) — and records success or failure in a marker byte.
- Evidence: `sh tests/busmodel.sh` -> banner + echo round trip PASS and the
  full ABI surface test PASS; all other suites still pass.

## 2026-12-04 full-system kickoff — increment 8: interprocessor protocol

- Added the RIA<->VGA protocol core [firmware/common/ipc.c](firmware/common/ipc.c):
  framed messages (sync, version, type, length, checksum), a resynchronizing
  stream decoder, and a version-negotiation handshake with timeout and
  ACK/NAK. Bounded at 64-byte payloads. Hardware independent, compiled into
  both firmware variants.
- Host-tested in [tests/ipc_test.c](tests/ipc_test.c) / [tests/ipc.sh](tests/ipc.sh):
  round trip, oversize rejection, checksum corruption detection, stream
  resync after garbage, both-sides handshake, version-mismatch NAK, timeout.
- Evidence: `sh tests/ipc.sh` -> 7/7 PASS; RIA and VGA firmware build clean on
  `pico2_w`/`pico2` and `pico` with ipc.c compiled in.

## 2026-12-04 full-system kickoff — increment 9: VGA text console buffer

- Added the hardware-independent VGA text console [firmware/common/vgatext.c](firmware/common/vgatext.c):
  a fixed 80x30 character-cell buffer with cursor, CR/LF, backspace, line
  wrap and scrolling, compiled into the VGA firmware.
- Host-tested in [tests/vgatext_test.c](tests/vgatext_test.c) / [tests/vgatext.sh](tests/vgatext.sh):
  clear/write, CR/LF, line wrap, scrolling, backspace.
- Evidence: `sh tests/vgatext.sh` -> 5/5 PASS; VGA firmware builds clean on
  `pico2` and `pico` with vgatext.c compiled in.

## 2026-12-04 full-system kickoff — increment 10: memory-load loop encoder

- Added [firmware/common/memload.c](firmware/common/memload.c): the encoder for
  the RIA's self-modifying bootstrap loop at $FFF0 (`LDA #byte; STA addr;
  BRA -7`) plus the operand offsets the bus layer patches as the CPU runs it.
  Compiled into the RIA firmware.
- Host-tested in [tests/memload_test.c](tests/memload_test.c) / [tests/memload.sh](tests/memload.sh):
  exact machine code, operand offsets and patching.
- Evidence: `sh tests/memload.sh` -> PASS; RIA firmware builds clean on
  `pico2_w` and `pico` with memload.c compiled in.

Next increment: wire the memload loop, PHI2, reset and register window into
the RIA action loop, and the VGA scanvideo renderer. These are bus-timing
bound: compile-verifiable here, timing-verifiable only on hardware. Confirm
RIA/VGA board revision (photos or stock banner) before flashing any image.

## 2026-12-04 full-system kickoff — increment 11: board revision confirmed

- Queried the stock console monitor read-only (UART break + `help` + `status`;
  no flashing, no writes). `STATUS` reports `RIA Version 0.32 W` and
  `VGA Version 0.32`, with Wi-Fi connected and 4.0 GB MSC0.
- Cross-checked against the official v0.32 build config: the RIA accepts only
  `pico2_w`/`pico2` and the VGA accepts `pico2`. The `W` suffix marks the
  Wi-Fi RIA. Therefore the board is **Pico 2 W (RP2350) RIA + Pico 2 (RP2350)
  VGA**, confirming the RP2350 build variant (`firmware/build.sh rp2350`).
- Updated [docs/HARDWARE.md](docs/HARDWARE.md) status from "confirm before
  flashing" to confirmed. The physical blocker for choosing the right UF2 is
  resolved; no image has been flashed.

Next: build the real RIA read-serve/direction machines and action loop, and
the VGA scanvideo renderer, then a first electrically-safe, recovery-capable
boot image. The bench diagnostic is electrically safe but would replace the
stock monitor (whose `FLASH` command is the recovery path) without yet
providing a working OS, so it is held back until the boot path exists.

## 2026-12-04 full-system kickoff — increment 12: RIA read-serve and direction machines

- Extended [firmware/ria/bus.pio](firmware/ria/bus.pio) with the data-bus
  direction gate (`ria_bus_dir`, release-while-parked, drive only on a window
  read during PHI2) and the poll-served read machine (`ria_read_serve`,
  captures A0-A4, hands the address to the core, drives D0-D7 with the
  returned register byte). The write-capture machine remains.
- Added their bring-up and a poll loop in [firmware/ria/bus.c](firmware/ria/bus.c)
  (`ria_bus_dir_init`, `ria_bus_read_serve_init`, `ria_bus_read_poll`), wired
  to `ria_core_reg_read()`. The poll-serve design is intentional for a slow
  first boot and can be replaced by DMA chaining later.
- Recorded the electrical derivation from the BSD-3-Clause RP6502 host PIO
  programs in [docs/PROVENANCE.md](docs/PROVENANCE.md).
- Evidence: `pico_generate_pio_header` assembles the new programs; RIA
  firmware builds clean on `pico2_w` and `pico` with them included. Timing
  validation is hardware-bound and not yet performed.

Next: RIA memory-load action loop and a first recovery-capable boot image;
then VGA scanvideo. These remain hardware-timing-bound.

## 2026-12-04 full-system kickoff — increment 13: memory-load boot validated

- Validated the entire memory-load chain in the host bus model via
  [tests/busmodel/action_boot_test.py](tests/busmodel/action_boot_test.py):
  program the `$FFF0` copy loop (`LDA #byte; STA addr; BRA -7`), release reset,
  patch the operands as the 65C02 runs the loop, skip the reserved
  `$FF00-$FFF9` region, write the vectors into the RIA window directly, swap
  the reset vector to `$0200` and boot to the kernel banner. This proves the
  loop machine code and patch protocol before any firmware runs on hardware.
- Added the firmware-side state machine [firmware/common/action.c](firmware/common/action.c)
  (tracks image position, emits the next byte/address, applies the patch),
  host-tested in [tests/action_test.c](tests/action_test.c).
- Evidence: `sh tests/busmodel.sh` -> action-boot PASS (64,768 bytes loaded,
  banner printed); `sh tests/action.sh` -> PASS; RIA firmware builds clean
  with action.c included.

Next: the hardware read-serve path (shadow register file + DMA) and the
action-loop event wiring, then VGA scanvideo and a first flashable image.
These remain hardware-timing-bound and are compile-verifiable here, not
electrically validated.

## 2026-12-04 full-system kickoff — increment 15: first physical RIA flash (supervised)

With the owner's "flash ria" instruction, I flashed the RIA and diagnosed the
first real boot on hardware. **Status: stock firmware restored; the board
needs a power cycle to re-enumerate.**

### What happened
- Dumped the stock RIA flash before flashing: `stock-ria-recovery.uf2`
  (8 MB full image, verified `RP6502-RIA-W` via `picotool info`) saved in the
  session folder.
- Flashed the bootable RIA image (`gizmo_ria.uf2`, rp2350-arm-s) via
  `picotool load -x`; the RIA rebooted into it and enumerated as `Pico`
  (2E8A:0009), proving the toolchain/flash chain and USB CDC work.
- Diagnosed the boot over USB CDC with instrumented builds. Real bugs found
  and fixed in [firmware/ria/bus.pio](firmware/ria/bus.pio) and
  [firmware/ria/bus.c](firmware/ria/bus.c) and [firmware/ria/main.c](firmware/ria/main.c):
  1. `wait pin` is base-relative, so the read-serve SM (in_base 16) waited on
     a nonexistent pin; `wait gpio` is absolute. Fixed.
  2. The bootstrap-loop operands were patched in a local array instead of the
     register window the CPU fetches; fixed to patch `core.regs[0x10]`.
  3. Data pins 8-15 were not PIO-owned (`pio_gpio_init`); fixed.
  4. The write-capture flooded the core with every bus cycle; gated on
     CS/RWB so only window writes are pushed.
- After the fixes, the CPU demonstrably boots to `$FFF0` and executes the
  copy loop (read counts and first-reads confirm it), but the **poll-served
  read machine cannot keep up with the 65C02**, corrupting execution. This is
  the same reason the reference uses DMA chaining; the next increment is a
  DMA read-serve (or a logic-analyzer timing pass) rather than more blind
  iteration.

### Recovery (owner action needed)
The RIA no longer enumerates over USB after the stock restore (the RP6502
needs a power cycle, not just a USB reboot). To recover:
1. **Power-cycle the RP6502** (unplug/replug its USB cable). It should
   enumerate again as `RP6502 Console`.
2. If not, **hold BOOTSEL on the RIA Pico** while powering on, then:
   `picotool load -x <session-folder>/files/stock-ria-recovery.uf2`

### Remaining to reach the first kernel banner
DMA read-serve (address/data chaining, as in the BSD-3-Clause reference),
then re-validate. No emulator result is claimed as hardware success.

## 2026-12-04 full-system kickoff — increment 14: bootable RIA firmware image

- Wrote the real RIA boot path [firmware/ria/main.c](firmware/ria/main.c):
  safe start, slow PHI2, program the `$FFF0` copy loop, release RESB, serve
  reads while patching operands (a `$FFF4` read triggers the next patch),
  re-assert RESB, swap the reset vector to `$0200`, release, then serve the
  register window and bridge the console over USB CDC.
- Added [firmware/embed_kernel.py](firmware/embed_kernel.py) and wired the
  kernel-image embedding into [firmware/build.sh](firmware/build.sh); the
  generated [firmware/ria/kernel_image.c](firmware/ria/kernel_image.c) is
  gitignored.
- Evidence: RIA firmware builds clean on `pico2_w` with the 64 KiB kernel
  image embedded (88 KiB `.bin`, 177 KiB `.uf2`, `rp2350-arm-s` per
  `picotool`). This is compile-verified only; the PIO phase timing and the
  `$FFF4` read-event detection are validated on hardware, not in the model.
- Still no flash: the recovery UF2 files are not yet available, and the bus
  timing must be validated on the board first.

Next increment: RIA read-serve and data-direction PIO machines, then the
memory-load action loop and independent VGA start-up. Confirm RIA/VGA board
revision (photos or stock banner) before flashing any image.

## Independent RIA: selected-cycle gate

The first physical RIA attempt reached the bootstrap at $FFF0, but did not
boot the kernel. This increment fixes two sources of avoidable bus traffic:
the write capture now compares CS/RWB explicitly, and the read server queues
only selected reads. The selected register is taken from the same pin
snapshot. The 32-instruction PIO0 budget still fits. The boot code holds
reset before USB setup, rejects unexpected kernel length, and derives the
slow bring-up clock from the configured system clock.

Verified on the development host: assembled PIO, both RP2350 firmware
builds, ten host regression entry points including the 65C02 bus model,
and the new PIO cycle-gate test (all CS/RWB states and all read registers).
The bus model reached the kernel banner and exercised console echo and
ABI v1. The new cycle-filter test does not model PIO timing or the electrical
bus. Neither Pico was flashed or accessed.

This remains the poll-served design; hardware-timed read service and
physical validation are still required. Building the VGA target does not
establish video output.

## Standalone boot handoff — December 4, 2026

- README, architecture and roadmap identify the standalone 65C02 kernel and independent RIA/VGA firmware as the product; the stock SDK userland is a reference only.
- Fixed the embedded image length guard: the linked image is 0xFE00 bytes including vectors, while only 0xFD00 bytes are copied to the modeled SRAM region. Validate the reset entry before boot.
- Wait for the branch fetch after the final store operand before handing off; install all six vector bytes and hold reset across multiple clock cycles. Physical SRAM readback remains unimplemented.
- Fixed an out-of-bounds empty XSTACK read and added regression coverage.
- Verified: RIA core and console, action event state machine, PIO cycle filter (3 tests), native modeled boot, full 64,768-byte modeled load and BRK ABI tests. Both RP2350 firmware targets compiled with the existing Pico SDK.
- No hardware accessed or flashed in this increment. The firmware is experimental; poll-serving timing, data-bus direction and SRAM verification remain release gates. VGA is still a diagnostic target.

## Standalone SRAM readback and paced bus — December 4, 2026

- Added a second native 65C02 boot loop (`LDA abs; STA $FFE3; BRA`) with a C verifier that compares each SRAM byte, advances the address, and latches mismatches. The kernel is released only after all 64,768 bytes match; mismatch, unexpected boot write or timeout holds reset.
- Replaced free-running PIO polling in the diagnostic candidate with software-paced SIO bus cycles. The CPU clock stays low between serviced cycles, and selected read data is driven only during the serviced read. Existing PIO sources remain available for later high-speed development. This is a diagnostic design choice, not a claim of measured timing or production performance.
- New instruction-level test compiles and exercises the actual C copy/readback state machines using the native CPU model. Verified full image copy and readback, kernel banner and BRK echo; injected corruption at $0200, $0300 and $FEFF independently prevented kernel entry.
- Passed action, boot, bus decode, memory-load, RIA core/console, PHI2, IPC, VGA text, PIO filter and native bus-model tests. Both RP2350 firmware targets build successfully. No hardware access or flashing in this increment.
- Remaining gate: verify electrical timing and GPIO ownership, then qualify boot on the actual board using recovery-capable hardware setup. VGA scanout remains unimplemented.

## Physical RIA qualification preparation

- Verified connected Gizmo's recorded USB identity and free console port; no firmware operation or serial command was issued.
- Preserved a byte-identical copy of the existing stock RIA recovery image outside the source tree. File metadata confirms RP6502-RIA-W, Pico 2 W, RP2350. Recovery has not been exercised in this increment.
- Isolated the actual software-paced bus implementation from the dormant PIO implementation. The GPIO mock regression passes all 128 CS/RWB/address combinations, checking clock and data ownership order and callback dispatch.
- Rebuilt both firmware targets and reran the full native bus model, including SRAM corruption rejection. Candidate metadata identifies Pico 2 W / RP2350. Physical GPIO timing and boot remain unverified. No hardware was flashed.

## Physical RIA trial and BRK correction

- Owner authorized the RIA flash and entered BOOTSEL. Confirmed original device metadata and matching USB location, then wrote and verified the diagnostic candidate from 5ab1d64. The application re-enumerated at the same location with the Pico SDK USB serial identity. VGA was not flashed.
- USB startup capture was empty; the later test input `HB-BOOT-OK\r` returned bytes `48 0d 0d ab` rather than the expected echo. The owner observed a blinking VGA cursor. This is not a successful physical kernel qualification; the precise boot stage was not captured.
- Disassembly exposed a real W65C02S ABI defect: LLVM-MOS emits a one-byte BRK opcode, but the processor advances its saved return address past a second signature byte. Added explicit signature bytes, corrected the CPU model (including decimal flag clearing on interrupt), and exercised nonzero signature bytes in the syscall regression. The corrected model passes native boot, ABI and complete SRAM readback with corruption rejection.
- Added persistent-in-RAM boot stage/counters and a bounded CPU TX prefix for USB status reporting on late connection, reconnect, failure or stage transition. Boot progress reports are emitted periodically only when attached. USB is not required for boot. The diagnostic image compiles; these reports have not yet been tested on hardware.
- Corrected candidate is a new build, not the firmware currently installed. No further flash was performed. The stock recovery image remains available locally.

## First successful standalone physical boot

The owner authorized the corrected ab31c94 RIA candidate. Verified the RP2350 chip identity, USB topology, candidate and recovery hashes, and wrote the RIA with flash verification enabled. The physical board reported all 64,768 SRAM bytes loaded and verified, then released the native 65C02 kernel. The USB console emitted `GizmoOS native kernel` and correctly echoed `HB-BOOT-OK\r\n` through the BRK syscall path. Raw transcript is preserved locally at `~/Gizmo-recovery/ria-ab31c94-boot.log`.

Final firmware counters at kernel release: loaded=64768, verified=64768, reads=1101092, writes=64768. This qualifies the observed diagnostic boot and console path, not high-speed timing, independent VGA, filesystem or full OS functionality. VGA firmware was not changed. Next: independent VGA display and native shell.

## Native USB shell

Preserved the byte-identical, physically proven RIA image outside the repository before rebuilding. The native 65C02 kernel now starts a bounded command shell using its own BRK ABI, with help, version, about, sysinfo, echo and clear. Input supports 63 printable characters, CR/LF/CRLF, backspace/DEL and Ctrl-C; overlong input is refused. Added a linker guard for the shell workspace and moved the syscall fixture outside kernel text. The host bus model passed 13 shell scenarios and stable stack checks, all ABI tests, full image readback and three corruption rejection cases. The 128-case GPIO regression and RIA core/action tests passed. Both firmware targets compiled. New candidate not flashed; the physical RP6502 still has the previous verified echo kernel. VGA remains unchanged.

## Physical native shell qualification

The owner authorized the 8e8c08a shell candidate. Verified the RIA identity and candidate hash; flashed and verified the device. Observed physical load and readback of all 64,768 bytes, native kernel banner and shell prompt. Nine USB console tests passed: help, mixed-case version with CRLF, about, sysinfo, echo, backspace, Ctrl-C, unknown command and clear. Transcript preserved at `~/Gizmo-recovery/ria-8e8c08a-shell.log`; exact passing UF2 preserved locally alongside the previous kernel and stock recovery images. RIA is running the shell; VGA unchanged. Independent display, storage and full-speed bus remain unqualified.

## Independent VGA candidate

Added 640x480 nominal 60 Hz PIO/DMA scanout, monochrome 80x30 text rendering, ASCII glyphs, cursor and clear handling, and a transmit-only framed console link from RIA to VGA. Corrected the GPIO11 alpha-hole/PIX clock documentation. Both RP2350 firmware builds pass. Host regression checked 420,000 sync positions, blanking, raster and framed terminal behavior; IPC, text, bus and native shell regressions pass. Physical display output remains unverified. The connected RIA still runs the previously qualified shell firmware. VGA chip identity and stock recovery image must be obtained before any VGA flash; do not flash the paired RIA transmitter before the independent VGA receiver is installed.

## First independent VGA flash

Owner authorized the VGA trial and connected its BOOTSEL port. `picotool` identified the installed RP6502-VGA image, RP2350 chip ID distinct from the RIA, and 4 MiB flash. Stock image metadata lists `pico2_w` (the actual module variant is not established by that build flag); original image reports RGB pins 6-10, 12-16, 17-21 and sync pins 26-27. Saved all flash to `~/Gizmo-recovery/stock-vga-recovery.uf2` (8 MiB UF2), verified it against the device and confirmed stock VGA program metadata. Flashed c1f3df4's monochrome VGA candidate and verified written contents successfully; rebooted into application. Awaiting visual confirmation of the VGA waiting screen. RIA was not changed; do not install the paired RIA transmitter until VGA scanout is confirmed.

## First physical independent VGA output

After the c1f3df4 VGA flash, the owner reported readable monitor text: `Gizmo VGA`, `Waiting for native RIA console...`, and an underscore cursor. This confirms visible independent scanout on the physical monitor. The reported first line differs slightly from the programmed `GizmoOS VGA` string; no pixel-level capture was made. Saved the exact flashed candidate alongside the verified stock recovery image. UART console forwarding and sustained timing remain to be qualified. The paired RIA candidate is built but not installed.

## First paired independent RIA/VGA qualification

The paired c1f3df4 RIA candidate was flashed and verified on the identified RIA. All 64,768 SRAM bytes passed physical readback. Four USB shell tests passed (help, version, about and echo HB-VGA-LINK-OK). The owner confirmed the monitor showed exactly the expected native shell transcript, including HB-VGA-LINK-OK. Both independent firmware images are now preserved as a matched known-good pair outside the repository. This qualifies the native console output path to the monitor; input remains USB on the RIA, and local keyboard, storage, and production bus speed remain open.

## Standalone USB keyboard candidate

Added separate RIA USB-host build with TinyUSB and native boot-protocol
keyboard input through the existing console FIFO. US ASCII mapping,
modifier handling, cancellation, rollover, held-key suppression and
backpressure tests pass. Existing shell, SRAM readback/corruption, paced
bus, VGA raster and RIA core tests pass. All three firmware variants build.
The paired physically verified UF2 images remain untouched in recovery.
No device was flashed. A physical keyboard trial requires the normal
RP6502 host cabling and independent power, not a Mac data connection
while the keyboard firmware is running.

## First standalone physical keyboard confirmation

The owner authorized the 3751a5b RIA USB keyboard candidate. RIA identity and firmware SHA-256 were checked, and flash verification completed successfully. The device was left in BOOTSEL for disconnection from the Mac before USB host operation. The owner subsequently reported that the physical keyboard works. The exact flashed UF2 is preserved in the recovery directory, together with the physically qualified VGA image and earlier USB console RIA image. Physical keyboard input is owner-confirmed; individual command, editing, replug, cold-boot and extended-run tests are not yet recorded. Storage and application loading remain open.

## Read-only storage foundation

Added a portable FAT16/FAT32 sector reader for the native RIA storage path. It handles primary MBR and unpartitioned volumes, root directory entries and fragmented 8.3 files, with no write interface. Synthetic fixtures pass on the development host, including malformed volume bounds, bad cluster chains and injected I/O failures. Integrated the test into the native host suite. USB MSC transport and the native kernel storage ABI are not connected yet; no firmware was flashed or physical storage accessed. See [docs/STORAGE.md](docs/STORAGE.md).

## Native ecosystem foundation

Added working ASCII reference, hexadecimal calculator and Nim to the independent shell; 26 model command/input cases pass including game exit, win/loss and stack stability. Added native assembly SDK, provisional application memory slot, GPK1 host pack/inspect/stage/catalog tool and package tests. SDK example runs via BRK in the 65C02 model using a model-only loader trampoline. Added VS Code workspace/tasks and ecosystem roadmap. No on-device package install or application loader yet. No hardware flashed.

## Experimental read-only USB storage transport

Added a separate keyboard-plus-MSC RIA build, leaving the keyboard-only
configuration intact. The TinyUSB adapter supports read-only LUN 0 on
512-byte media, bounded single-sector reads, residue/error handling,
removal and late-completion protection. FAT mounts bind to the media
generation. Transport mocks and the native host suite pass; all four
firmware variants compiled. The kernel storage ABI is not connected yet;
no physical device or disk was accessed, and nothing was flashed.

## Expanded native shell physical qualification — December 5, 2026

Owner authorized the f99b6b9 keyboard-only RIA candidate. Verified the installed prior known-good image before writing; flashed and independently verified the candidate (SHA-256 `4c9d3a29a992abd14fa635d1a1da1ac1a914a802d8cf80d95db2ef9898ae2304`). VGA was unchanged. Owner confirmed standalone boot and reported all good after the requested help, calculator, ASCII table, Nim and clear checks. No individual transcript was captured. Exact tested image preserved locally as `gizmo-ria-f99b6b9-standalone-pass.uf2`. This qualifies the owner-tested shell and built-ins, not the later USB MSC candidate, application loader or sustained operation.

## N01 native storage service and shell client — December 5, 2026

Implemented in commit `3b2f2c1`; listing-cursor hardening and the
acceptance procedure follow in `fe789dd`.

Connected the read-only USB MSC transport to a versioned storage service
(storage ABI v1) and the native 65C02 shell. `$FFE3` queues a command; the
RIA main loop executes it outside every bus phase and publishes a busy flag
and result. Request and response blocks are bounded to XRAM `$F000-$F0FF`
and `$F100-$F1FF`. `INFO`/`MOUNT`, `LS`, `STAT` and `CAT` return formatted,
length-prefixed payloads; `CAT` streams escaped chunks with explicit
consumed counts so the client makes bounded progress. Mounts are bound to
the transport media generation, and each command is limited to 64 sector
reads.

Added `ls`, `cat NAME`, `stat NAME`, `mount`, `df` and `pwd` to the native
shell. Invalid names and every storage error report `<line>: <reason>`
without unbalancing the stack. The shell workspace moved to `$1000-$1049`
to fit the new code; zero page `$12-$1C` is now kernel-owned. The kernel
still starts at `$0200`; application space `$2000-$EFFF` is unchanged.

New host coverage: `tests/storage_service.sh` exercises the service over a
synthetic FAT16 volume, including fragmented files, paging, escaping, bad
names, missing media, replacement, mount failure and injected sector
errors. `tests/busmodel/storage_test.py` compiles the real service and FAT
reader into a shared library and drives the actual 65C02 shell transcript,
including busy polling, a 700-byte fragmented file, control-byte escaping,
media removal and an unsupported build. `sh tests/native_host.sh`,
`sh tests/busmodel.sh`, `python3 tests/pkg_test.py`,
`sh sdk/build-example.sh`, `python3 tests/busmodel/sdk_test.py`,
`sh tests/storage_host.sh`, `sh tests/fat_ro.sh` and `sh firmware/build.sh`
all pass.

Artifacts (Release, RP2350; no device was flashed):

| Variant | Path | SHA-256 |
| --- | --- | --- |
| RIA diagnostic | `build/firmware-rp2350-ria/gizmo_ria.uf2` | `b077fc9e590e9e0554e711e455b5fd7cdb891033af5fd05ea8f1adffb48d2bdd` |
| VGA | `build/firmware-rp2350-vga/gizmo_vga.uf2` | `717c5fb017b98fae436bc67858e401f3ed40cdef7137b8c25c9a179baa248abf` |
| RIA keyboard | `build/firmware-rp2350-ria-keyboard/gizmo_ria.uf2` | `0eb87839d69cfb60427e9e33acc7ee55b891228c68a4c9c835084357be443757` |
| RIA keyboard + storage | `build/firmware-rp2350-ria-storage/gizmo_ria.uf2` | `7236acbcaefce3b23256e2bd00487d8c23ef03a37aa352a97125d2984a43964e` |

The listing keeps a sequential cursor so a large root directory does not
re-walk earlier entries and exhaust the per-command read budget.

Limitations: no physical storage, hub, removal or keyboard-coexistence
test; root-only 8.3, FAT16/32, one LUN; no writes, subdirectories, long
names or seek handles. The keyboard-only known-good image remains
recoverable outside the repository. Physical acceptance requires owner
authorization and a disposable synthetic USB drive; the procedure is in
[docs/STORAGE.md](docs/STORAGE.md). Do not flash for storage testing yet.

## N02 direct connection: authenticated diagnostic protocol — December 5, 2026

Implemented in commit `9eb85ea`.

Implemented the host-testable half of the direct-connection milestone and a
compile-only Wi-Fi link. Nothing joined a network and no device was opened.

- **Protocol v1** (`firmware/common/net_diag.c`): every frame is HMAC-SHA256
  tagged. HELLO/CHALLENGE/AUTH use the pairing key, later frames the session
  key derived from both nonces. Bounded at 96-byte payloads, 5 s handshake,
  120 s idle, 20 ms command gap, 128 commands, two connections and no
  allocation. Sequences must strictly increase; nonces cannot be reused.
- **Crypto** (`firmware/common/sha256.c`): SHA-256 and HMAC-SHA256 written
  for portable C99, checked against the FIPS 180-4 and RFC 4231 vectors.
- **Allowlist**: only `version`, `help`, `status` and `mount`. No pathway to
  write storage, flash, reset, read memory or run a command.
- **Mac client** (`tools/gizmo_diag.py`): pairs with a 32-byte key file,
  paces commands, verifies device frames, and self-tests against the real
  protocol code behind a loopback socket.
- **Wi-Fi link** (`firmware/ria/net_link.c`, `firmware/ria/lwipopts.h`):
  CYW43 association with backoff, lwIP poll-mode TCP listener on 45173,
  started after kernel release so boot never depends on the network.
  Credentials come from a git-ignored `firmware/ria/net_credentials.h`;
  without it the build option is refused with an explanation.

Tests: `sh tests/native_host.sh` (now includes `sha256` and `net_diag`),
`sh tests/net_diag.sh`, `sh tests/busmodel.sh`,
`python3 tests/pkg_test.py`, `sh sdk/build-example.sh`,
`python3 tests/busmodel/sdk_test.py` and `sh firmware/build.sh` all pass.
The four existing UF2 images are byte-identical to the previous increment.

The network variant compiles (text 417,076 / BSS 109,172 bytes with lwIP and
CYW43) but is not a candidate: it was configured with synthetic placeholder
credentials for a compile check, and that build tree and header were deleted
afterwards. It has never associated with an access point, never accepted a
connection, and Wi-Fi coexistence with USB host and storage is unmeasured.

Limitations: no hardware network qualification, no TLS, no file transfer, no
DNS or HTTP client, no key rotation protocol, and no remote diagnostics
beyond the four commands. Physical qualification requires owner approval,
the owner's own credentials and a paired Mac client; the procedure is in
[docs/DIRECT-CONNECT.md](docs/DIRECT-CONNECT.md).

## Storage candidate flashed — December 5, 2026

Owner authorized the keyboard-plus-storage candidate. The RIA was presented
in BOOTSEL and reported the installed `gizmo_ria_keyboard` image on RP2350.

- Preserved the installed program first: `picotool save -p` to
  `~/Gizmo-recovery/ria-pre-storage-2026-12-05.uf2` (184,832 bytes,
  SHA-256 `f39d7c5a2212726658c34c59128436e298f280483cc1b581fb4e23c02e5e74b3`).
- Wrote `build/firmware-rp2350-ria-storage/gizmo_ria.uf2`
  (SHA-256 `7236acbcaefce3b23256e2bd00487d8c23ef03a37aa352a97125d2984a43964e`)
  with `picotool load -v` and confirmed it with `picotool verify`; both the
  write and the verification reported OK. `picotool info` now reports
  `gizmo_ria_storage` on RP2350.
- The exact flashed UF2 is preserved as
  `~/Gizmo-recovery/gizmo-ria-7236acbc-storage-candidate.uf2`.
- The helper is dry-run by default and required the exact candidate hash;
  it also detected the bootloader through `picotool` because the RP2350
  bootloader does not appear as an IOUSB node.

The image stayed in BOOTSEL at write time. The owner then powered the
machine off, disconnected the Mac and rebooted standalone; the RIA left
BOOTSEL and no longer appears on USB, which is the expected state for a
keyboard-host build. No boot transcript, prompt, listing or read has been
recorded yet, because that build exposes no USB serial console and the
console path is the VGA monitor, which only the owner can see.

Offline artifact check (UF2 decoded to a flat image): the flashed file
contains `GizmoOS native kernel`, the updated shell help
`ls  cat NAME  stat NAME  mount  df  pwd`, `GizmoOS 0.1.0-dev / ABI 1.0`,
`GizmoOS storage v`, `no USB media` and `read-only`, so the flash carries
the storage kernel rather than a stale image. This is content evidence, not
runtime evidence.

Physical boot, MSC enumeration, keyboard coexistence, `ls`/`stat`/`cat`
over a real drive, removal and reinsertion remain **unverified**. VGA was
unchanged. Recovery: `gizmo-ria-f99b6b9-standalone-pass.uf2`, or the
pre-flash dump above.

## First physical storage mount — December 5, 2026

The keyboard-plus-storage candidate booted standalone on the physical
RP6502 and the native shell reported a mounted volume: `mount` returned
`GizmoOS storage v1.0: 7825400 sectors, FAT32, mounted read-only` (the
owner transcribed it from the monitor).

This is the first hardware evidence for the native storage path. It
qualifies, for one 4 GB FAT32 medium:

- boot and kernel entry with the keyboard and MSC host stacks both built in,
- USB mass storage enumeration on the RIA host port,
- FAT32 boot-sector parsing and mount on real media (the host tests used
  synthetic images only),
- the storage service mailbox running from the main loop without stalling
  the console, since `mount` returned a prompt-ready line.

Not yet observed: `ls`, `stat`, `cat` over real files, control-byte escaping
on real data, removal and reinsertion, keyboard echo during a read, and
sustained operation. No write path exists. VGA was unchanged.

## Physical listing and FAT32 geometry coverage — December 5, 2026

The owner then ran `ls` at the physical shell and reported that it worked:
the FAT32 root directory listed over real USB mass storage and the prompt
returned. Combined with the earlier `mount`, enumeration, FAT32 boot-sector
parsing, the root cluster chain and the service mailbox are now confirmed
on hardware.

The exact listing was not transcribed, so entry formatting and the
empty-directory case are still unobserved on real media.

To de-risk the remaining file path, added `tests/fat_ro_geometry_test.c`
(`sh tests/fat_ro_geometry.sh`, part of `tests/native_host.sh`). It
synthesises a volume with the same dimensions as the owner's drive
(7,825,400 sectors, 8-sector/4 KiB clusters, 977,196 clusters, a
998,400-entry FAT) and checks:

- mount arithmetic at that scale,
- a root directory that spans two clusters, with the target entry in the
  second one,
- random access across cluster boundaries in a 3-cluster fragmented file,
- a whole-file read to the exact end, an empty read at EOF and a range
  error one byte past it,
- 71 sector reads for the entire mount/listing/read sequence.

The previous fixtures used single-sector clusters and tiny volumes, so this
arithmetic was untested until now. These remain host results; the physical
observations are the `mount` and `ls` above.

## Shell workspace overlap fix and bare-command usage — December 5, 2026

Physical use found two shell defects introduced when the workspace moved to
`$1000` for the storage commands.

- Bare `cat` and `stat` printed `Unknown command` because only the
  `cat `/`stat ` prefixes were matched. They now print a usage line.
- The real defect: `line_len`, `overflow`, `last_cr` and the `calc`, `nim`
  and `ascii` state were still at `$0C40-$0C49`, which the kernel's string
  table now occupies. Every keystroke overwrote `msg_bad_request`, so an
  invalid name printed `: in\x10` instead of `: invalid 8.3 name`. All
  workspace variables now live at `$1040-$1049`, matching the documented
  window.
- `kernel/build.sh` now fails if any `.set` workspace address falls inside
  the kernel text range `$0200-$0FFF`, which is how this slipped through.
  The guard was checked against the old value and rejects it.

Verified: `tests/busmodel.sh` (26 shell/app cases), the storage transcript
(including the new bare-command usage lines), `tests/native_host.sh`,
`tests/pkg_test.py` and the SDK model test pass. All four firmware variants
rebuild; the storage candidate is now
`1da94fe8d211fb82d6924fc830247e5b07f83e1f3a53396c0f05223757d6892e`.

The physical device still runs the previous build (`7236acbc…`), where a
valid `cat NAME` works but an invalid name produces a garbled message. A
reflash is needed to carry the fix.

## Fixed storage candidate flashed — December 5, 2026

Owner authorization covered the corrected build. The RIA was presented in
BOOTSEL reporting the previous `gizmo_ria_storage` image, and the fixed
candidate was written with `picotool load -v`, confirmed by `picotool
verify` (OK), and re-checked with a second `picotool verify` (OK).

- Candidate: `1da94fe8d211fb82d6924fc830247e5b07f83e1f3a53396c0f05223757d6892e`
- Preserved as `~/Gizmo-recovery/gizmo-ria-1da94fe8-storage-fixed.uf2`
- Previous build still preserved as
  `~/Gizmo-recovery/gizmo-ria-7236acbc-storage-candidate.uf2`

Both images occupy the same 403-block extent, so `picotool info`'s
`binary end` is identical between them; the post-write `verify` against the
new file is the evidence that the device holds the fixed build, not the
old one.

The device stayed in BOOTSEL. Physical boot and the shell transcript on
this build remain to be observed by the owner.

## Physical use: directory scan fixes — December 5, 2026

The owner reported that `stat` worked on files but errored on a directory
name, and that `cat` on a missing name reported a read error. Both trace to
one defect.

`ls` pages one entry per service call, but `stat` and `cat` run a full
`fat_ro_find`, and the directory reader re-read the same 512-byte sector for
every entry. With a 64-read command budget, a root directory holding a few
dozen files exhausted the budget part-way through the scan; the failure was
then mapped to `STORAGE_IO`, which is why it surfaced as "read error".

Fixes:

- `fat_ro` keeps a one-sector directory cache (`dirbuf`, 512 bytes), so
  walking a directory costs one read per sector instead of one per entry.
  The geometry test's total read count fell from 71 to 36, and a full-root
  `stat` in the service test costs one read.
- The per-command budget rose from 64 to 256 sector reads and is exposed as
  `read_limit` for tuning.
- Exhausting the budget now reports `STORAGE_BUDGET` (9) instead of
  `STORAGE_IO`, and the shell prints `directory too large to scan; try
  again`, so a budget stop can never masquerade as a media failure.

The new result code is an ABI addition, so storage is now v1.1: commands,
block layout and the register interface are unchanged, and the INFO line
reports the version. `tests/busmodel/storage_model.py` now rebuilds its
shared library when the service or FAT headers change, which the bump
exposed.

Verified: `tests/fat_ro.sh`, `tests/fat_ro_geometry.sh`,
`tests/storage_service.sh` (including the scan-cost and distinct-budget
cases), `tests/native_host.sh` and `tests/busmodel.sh` pass. The storage
candidate is now
`214feabfe129869f8163682e8b2a9e463ea5ee0067fa8879f0ff5967fe8f09b0`
(106,972 text / 73,544 BSS).

Not yet flashed; the device runs `1da94fe8…`, where directory `stat` and
missing-file `cat` on a large root still report a read error.

## Storage v1.1 flashed — December 5, 2026

The directory-scan fix was written to the RIA with `picotool load -v`,
confirmed by `picotool verify` (OK) and verified a second time against the
same file (OK).

- Candidate: `214feabfe129869f8163682e8b2a9e463ea5ee0067fa8879f0ff5967fe8f09b0`
- Preserved as `~/Gizmo-recovery/gizmo-ria-214feabf-storage-v11.uf2`
- Previous builds kept: `gizmo-ria-1da94fe8-storage-fixed.uf2`,
  `gizmo-ria-7236acbc-storage-candidate.uf2`, and the pre-storage dump
  `ria-pre-storage-2026-12-05.uf2`.

The device stayed in BOOTSEL, so no kernel has run under this build yet.
Expected on boot: `df` reports `GizmoOS storage v1.1`, a directory `stat`
prints `directory, attr 10`, and `cat` on a missing name prints
`not found` rather than a read error.

## Clearer directory message — December 5, 2026

Physical use of `cat` on a directory name printed `not supported`. The
refusal is deliberate: `cat` must not dump a directory's bytes. The message
was the problem.

`CAT` now returns `STORAGE_IS_DIR` (10) for a directory entry and keeps
`STORAGE_UNSUPPORTED` (7) for a volume label, so the shell prints
`<name>: is a directory; use ls` instead of a generic refusal. Storage
reports v1.2; commands, block layout and the register interface are
unchanged.

Verified with `tests/storage_service.sh`, `tests/busmodel/storage.sh`
transcript, `tests/native_host.sh`, `tests/busmodel.sh` and
`firmware/build.sh`. Candidate
`30ae2476626fe76faddf225c5cfa5cb50a0c371c0dd3cf1ace33f0359dd00bc0`;
not yet flashed.

## Read-only storage qualified on hardware — December 5, 2026

After flashing storage v1.1, the owner ran the acceptance set and reported
"all good". Combined with the explicit reports collected during the trial,
the following are now qualified on the physical RP6502 with a real 4 GB
FAT32 drive:

- USB mass-storage enumeration on the RIA host port, alongside a keyboard
  on the same port (owner-confirmed; no keyboard stalls were reported
  during reads),
- FAT32 mount: `GizmoOS storage v1.0: 7825400 sectors, FAT32, mounted
  read-only`,
- root listing: `ls` returned the directory and the prompt,
- `stat` on regular files,
- `stat` on a directory (after the v1.1 directory-scan fix),
- `cat` on a real file, and `cat` on a missing name reporting `not found`
  rather than a read error,
- the previously separate cases: a bare `cat` prints usage, and `cat` on a
  directory is refused.

Evidence quality: the mount and `ls` results were transcribed; the rest are
owner-reported without per-command text. There is no captured terminal
transcript because this build exposes no USB serial console. That is a
recording limitation, not an open defect.

Still unqualified: drive removal and reinsertion were not separately
reported for this build; subdirectories, long names, FAT12, writes, seek
handles and sustained operation are not implemented or not exercised.

The device runs v1.1 (`214feabf…`). The source tree is one message ahead at
v1.2 (`30ae2476…`), which changes only `cat`-on-directory wording; the
device is functionally complete for the read-only milestone.

## Safe write layer, host-tested — December 5, 2026

Added `firmware/common/fat_rw.c`: create, delete and rename for regular
files in the root directory, with no overwrite path and bounded work. It is
not linked into any firmware, so the device remains read-only; the MSC
transport has no write command at all.

Design decisions:

- Commit ordering makes an interrupted operation leak clusters, never
  corrupt: `create` writes data, then the FAT chain, then the directory
  entry; `delete` clears the entry before freeing clusters; `rename`
  patches the name in place.
- Both FAT copies are updated so a mount using the second copy stays valid.
- At most 256 clusters per file (1 MiB at 4 KiB clusters). The directory
  slot is located before any write, so a full directory fails early.
- `fat_rw_check` counts allocated FAT entries, walks every file chain and
  compares length to the recorded size, reporting leaked clusters.

Tests (`tests/fat_rw.sh`, part of `tests/native_host.sh`) run against a
real FAT16 volume with two FAT copies: create, multi-cluster create with
remount, delete, rename, empty file, duplicate refusal, bad names,
directory refusal, the size bound, FAT-copy equality, and an injected
failure at every write of a create and of a delete. Every failure must
leave the volume mountable, existing files byte-identical, and the new file
absent or complete.

Also recorded for the storage ABI: `fat_ro_t` gained `fat_sectors` and
`fat_count`. Nothing on the device uses them yet, but they change the
struct layout, so the firmware image differs from the flashed one:
`bd6db7d81db994ee15c4ee459b06b738ee6f3a896f2c6cc3652b423ad371a5a6`
versus the device's `214feabf…`. The functional difference is only the
`cat`-on-directory message; a reflash is optional.

Limitations: no truncation, seek handles, directories, long names, FSInfo
maintenance, filesystem repair, or transport-level write. Nothing has
written to real media.

## Storage v1.2 flashed — December 5, 2026

Wrote the aligned build so the device matches the tree again, closing the
gap left when the write layer added fields to `fat_ro_t`.

- Candidate: `bd6db7d81db994ee15c4ee459b06b738ee6f3a896f2c6cc3652b423ad371a5a6`
- Write and both verifications reported OK; `picotool info` now ends at
  `0x100191f4`, distinct from the previous build's `0x100191dc`.
- Preserved as `~/Gizmo-recovery/gizmo-ria-bd6db7d8-storage-v12.uf2`.

Functional delta from the qualified v1.1 is only the `cat`-on-directory
message plus two struct fields unused by the device. The device stayed in
BOOTSEL; boot on v1.2 is not yet observed. Expected: `df` reports
`GizmoOS storage v1.2`.

## Read-write storage path, host-tested behind a separate build — December 5, 2026

Completed the write path end to end without enabling it on the device.

- MSC transport: `tuh_msc_write10` added behind `GIZMO_STORAGE_WRITE`, using
  the same single-sector transfer state machine as reads, so residue,
  timeout, quarantine, removal and generation checks all apply unchanged.
  The mock test asserts a write is submitted as a write and a read as a
  read, and that stale generation tokens are refused before any transfer.
- Storage ABI: `WRITE` (`$06`, create from inline data), `DELETE` (`$07`)
  and `RENAME` (`$08`), with results 11 (exists) and 12 (no free cluster).
  Name validation is shared, so a rename target follows the same 8.3 rules.
- Shell: `write NAME text`, `del NAME` and `ren OLD NEW`, plus usage lines.
  Kernel text now ends at `$0ECD`, leaving 307 bytes below the workspace.
- A rename target used to be rejected if it contained a dot; the shared
  parser fixed that before it shipped.

Verification: `tests/storage_host_write.sh`, `tests/storage_service_write.sh`
(create, read-back, duplicate refusal, delete, rename, collision, injected
write failures on a real FAT16 volume), the 65C02 model transcript against a
writable volume (write, cat, stat, rename, delete, empty file, bad name,
original files intact), plus `tests/native_host.sh`, `tests/busmodel.sh`,
`tests/pkg_test.py` and the SDK model test.

Artifacts (no device was flashed or written):

| Variant | Path | SHA-256 |
| --- | --- | --- |
| RIA keyboard + storage (read-only) | `build/firmware-rp2350-ria-storage/gizmo_ria.uf2` | `f180848f5457d43b5d67affa24b95d64375bba51920dc35cb68e4d21fa51f647` |
| RIA keyboard + storage, writable | `build/firmware-rp2350-ria-storage-write/gizmo_ria.uf2` | `67a46c0f3233f117ad00cd7ae42c359ddb8d21c7cf44029443c209a9980ffe8c` |

The read-only image hash changed only because the shell gained the three new
commands, which the read-only service answers with `not supported`. The
device still runs `bd6db7d8…`; a reflash would align it again.

The writable build (113,016 text / 76,196 BSS) must not be flashed without
owner approval and a throwaway drive. No physical write has been attempted.

## Raw read command for loaders — December 5, 2026

`CAT` escapes control bytes, so it cannot fetch a binary image. Added
storage command `READ` (`$09`): same request layout as `CAT` (8.3 name at
+0, u32 offset at +13), response `u16` bytes consumed followed by up to 253
verbatim bytes, and `END` with a zero header at end of file. Directories
and the volume label are refused.

One defect found while testing: the service's generic "drop the payload on
error" rule also cleared the `END` reply, so the last chunk reported a
negative length. `READ` is now exempt, like `CAT`.

Verified by `tests/storage_service.sh` (verbatim control bytes, 700-byte
chunk reassembly, end-of-data, directory and missing-name cases) plus
`tests/native_host.sh` and `tests/busmodel.sh`. Candidates now
`a0bab5f1…` (read-only) and `d7df4802…` (writable); the device still runs
`bd6db7d8…`, so one reflash will align it whenever convenient.

No loader is implemented yet; this removes the obstacle that would have
corrupted binary payloads.

## Storage v1.3 flashed — December 5, 2026

The RIA was found in BOOTSEL with `bd6db7d8…` installed. Wrote the current
read-only candidate so the device matches the tree again.

- Candidate: `a0bab5f15820a536c19dedc04d04ff7aab9c23309598c299dd44ee4cb79cd10b`
- `picotool load -v` and two `picotool verify` passes reported OK; the
  installed image now ends at `0x10019304`, distinct from the previous
  `0x100191f4`.
- Preserved as `~/Gizmo-recovery/gizmo-ria-a0bab5f1-storage-v13.uf2`.

This build adds the `write`/`del`/`ren` commands, which report
`not supported` because the read-only build has no media write callback,
and the raw `READ` command used by future loaders. No write capability
exists in this image. The device stayed in BOOTSEL; boot is not yet
observed.

## Storage v1.3 boot reported — December 5, 2026

Owner reported the machine booted after the `a0bab5f1…` flash. The read-only
path was already qualified on v1.1/v1.2 and this build changes only the
shell's command set (three commands that answer `not supported`) and the
service's raw `READ` command, so no new storage behaviour is claimed from
this boot. No transcript was captured; the console remains VGA-only for
this image.

The owner then confirmed `del` answers `not supported`, which only the v1.3
image does, so the flashed build is the one running.

## Native application loader — December 5, 2026

`run NAME` loads a file from storage into the application slot at `$2000`
and calls it.

- The shell requests the file through the service's raw `READ` command in
  bounded chunks, copying each chunk into `$2000` onward with the 65C02
  `STA (zp)` instruction. The offset for the next request is derived from
  the write pointer, so no extra counter is needed.
- Images are limited to `$1000` bytes. An empty file or one that would
  exceed the limit is refused before any code runs. Errors use the existing
  storage messages.
- The application is entered with `JSR` and must return with `RTS` with a
  balanced stack; it may use the console ABI. This is a loader for trusted
  programs, not process isolation.

Memory map changes to make room:

| Range | Use |
| --- | --- |
| `$0200-$1EFF` | kernel text (linker asserts `<= $1F00`) |
| `$1E00-$1E49` | shell workspace (moved from `$1000`) |
| `$1F00-$1FFF` | reserved scratch page for test programs and trampolines |
| `$2000+` | application slot |

The workspace move gave the kernel ~3.8 KB of growth instead of 307 bytes.
Because kernel text now extends past `$1000`, the model tests that place
programs there moved to `$1F00`: `syscall_test` and the SDK trampoline, with
their markers at `$1FF0` so they cannot overwrite kernel code. The CPU model
gained the 65C02 `STA (zp)` and `LDA (zp)` opcodes it was missing.

Verified: the model transcript loads the SDK example (`build/sdk/hello.gpk`)
through `run APP.BIN`; it prints `Hello from a native GizmoOS application!`
via the console ABI, returns with `RTS`, and the shell continues to answer
`version`. A missing file reports `not found`, bare `run` prints usage, and
`stat APP.BIN` reports its size. `tests/busmodel.sh`,
`tests/native_host.sh`, `tests/pkg_test.py` and the SDK model test pass.

Root filesystem after this change: read-only candidate
`b65d8c6ca75c9dfb8862682c812aa070b580709ae796a5033e8c893a863006a4`. Not
flashed; the device runs `a0bab5f1…`.

## Native SDK / loader alignment — December 5, 2026

- The SDK linker and GPK1 host tool now enforce the actual 4096-byte native
  loader limit. The kernel link boundary is the start of shell workspace,
  not the subsequent scratch page.
- `gizmo_pkg.py export-raw` validates the package and creates a new FAT 8.3
  .BIN file in an explicitly chosen staging directory; it cannot overwrite
  an existing file and performs no device discovery.
- The bus-model test builds the example before running the storage transcript.
  Empty, 4096-byte and 4097-byte FAT files are tested, including an unchanged
  byte beyond the application slot and a working shell after every case.
- Verified on host: package suite (4 tests), bus-model suite, native host
  component suite, SDK trampoline test, and byte-for-byte raw export.
- No physical access, flash or media operation performed. Firmware and real
  application execution on device are separate gates.

The full firmware build completed for RIA, VGA, keyboard, read-only storage
and experimental writable storage. The read-only loader UF2 SHA-256 is
`b65d8c6ca75c9dfb8862682c812aa070b580709ae796a5033e8c893a863006a4`,
identical to the earlier unflashed loader image. The optional Wi-Fi target
was skipped because the private configuration header was absent. No
hardware access was performed. The exported HELLO.BIN SHA-256 is
`5ca71ef8e3a48402adb3f1baba2d331a3fa5f1a64b4245204e7fef9ee2b44def`.

## Native starter applications — December 5, 2026

Added catalog, hexadecimal digit converter, Nim and temporary console
scratchpad as independent SDK programs. Built GPK1 packages and ran each
through the actual FAT storage loader in the 65C02 model, with interactive
input cases and return-to-shell checks. The bus-model suite now builds and
tests the applications automatically. Physical transfer and qualification
remain pending: the current recorded device image predates the loader.

## Physical native application trial — December 5, 2026

The maintainer moved the 4 GB FAT32 USB drive to the Mac. All five starter
BIN files were copied without overwriting existing files, and each copied
payload matched its SHA-256 manifest. The drive was safely ejected and
returned to Gizmo; the maintainer confirmed the files were visible.
The prior storage v1.3 image was verified on the identified RIA before
flashing read-only loader candidate `b65d8c6ca75c9dfb8862682c812aa070b580709ae796a5033e8c893a863006a4`.
Flash verification passed; the recovery copy was preserved and VGA was
untouched. The maintainer then reported `run HELLO.BIN` worked on the
physical machine. This is owner-reported acceptance, not a captured
console transcript. Interactive applications still require physical tests.

## Application expansion — December 5, 2026

Maintainer reported the interactive Nim test worked. Added a full-screen
RAM-only editor and a bounded 8-bit stack interpreter. The native shell
now includes an interactive seven-entry application launcher. The model
passed launch, missing file, cancellation, arithmetic and editor tests.
Corrected absolute,Y ALU decoding in the CPU model, exposed by the stack
interpreter. No flash performed for the new launcher.

## Escape key correction — December 5, 2026

Maintainer reported the editor would not exit. The USB HID translator
omitted usage 41 (Escape), even though native programs accepted ASCII 27.
Added the mapping and regression checks for press, hold and repeat after
release. Added Ctrl-C as an alternate exit to all five interactive native
applications. Keyboard and 65C02 application tests passed. Hardware
verification remains pending; the previous loader image is recoverable.

## File creation and starter inventory — December 5, 2026

Added optional BRK call 4 for a bounded 215-byte create request, restricted
to application SRAM and a maximum 200-byte payload. PEDIT uses Ctrl-S to
create numbered notes without replacing existing files. The read-only
model refuses saves; the write-enabled model saves and reads back the
exact bytes, refuses a duplicate, and returns to shell. Invalid pointers
are rejected. The eight-entry launcher and `pkg list` inventory query real
FAT entries. The raw READ service now reports partial sector I/O failures
instead of success, with a targeted regression. Physical write tests
remain pending; no physical media was accessed in this development step.

## First physical write trial — December 5, 2026

Owner confirmed the read-only menu/Escape firmware worked. The original
4 GB PICO6502 drive received PEDIT.BIN, with a root-file hash baseline
saved outside the drive. Write candidate db8eab78 was installed and
verified. Owner reported `write GZTST.TXT Hello Gizmo` returned read error.
No physical write success claimed. Review identified a plausible cause:
allocation reread the same FAT sector for every occupied cluster and
could exhaust the 256-read service budget before any write. Changed to
one read per FAT sector and distinguish budget exhaustion from I/O.
Also stop name searches at the end marker, preserve FAT32 reserved high
bits and do not modify a quarantined USB DMA buffer. A dense allocation
regression with 2998 occupied clusters passes. Inspect the physical test
volume on the Mac before retrying; Y must remain disconnected.

## Expanded memory and native EhBASIC — December 5, 2026

Owner requested full use of Gizmo hardware. Expanded loader and SDK
limit from 4096 to 57088 bytes, using CPU SRAM $2000–$FEFF without
changing the device register window or XRAM mailbox addresses. Full-size
load, oversize rejection, application suite and package tests pass.
Built Lee Davison's EhBASIC 2.22p5 RP6502 source at pinned revision
703b0537 locally with cc65 2.19. Native adapter saves shell zero page
and stack, supplies polled input/output, restores context on Escape,
and explicitly refuses LOAD/SAVE. Model cold boot reports 44031 free
bytes; arithmetic, stored FOR/NEXT program, strings, signed FRE, SAVE
refusal and shell return pass under py65. No upstream interpreter source
added to repository; no release or flash. Hardware clock remains variable
with diagnostic timing, not qualified at the platform maximum.

## Y directory profile and native path support — December 5, 2026

Owner specified Y only for GizmoOS. Backed up and hash-verified 283
files before reorganizing the 62.9 GB FAT32 drive. Moved 111 prior
platform files to LEGACY; kept eight native binaries in root for
compatibility and copied them into APPS, GAMES, LANG and UTILS. Added
SYSTEM/LAYOUT.JSN and DOCS/README.TXT. No files deleted.
Storage v1.3 implements bounded directory traversal and shell
CD/PWD/LS/CAT/STAT/RUN with nested absolute/relative paths. FAT16 and
FAT32 fragmented subdirectory tests, shell path tests, previous app
regressions and media-reset tests pass. Root-only mutation remains
experimental; Y is not authorized for experimental firmware writes.
No flash performed.

## Physical qualification and BASIC startup optimization

Owner manually installed read-only RIA storage v1.3, verified with
picotool against SHA256 1716c49a28e5fbac4a9a02f054cefb2bbb1babf936a2f0b056ec918e24a47866.
Owner reported EhBASIC started from Y and executed a BASIC command.
The original interpreter was slow to start. Fixed-arena initialization
replaces its redundant RAM scan after verified kernel boot. Model
cycles reduced from 1734942 to 15843; 44031 bytes free and BASIC
regressions unchanged. Full scan remains available with EHBASIC_FULL_SCAN=1.
Original image preserved locally; optimized image not installed on Y.
No bus timing change.

## Read-only storage cache

Owner confirmed faster EhBASIC startup on Y. Added eight-sector read-only
cache; identical 10,376-byte fragmented application test reduced physical
read callback count from 483 to 25. Remount, removal, replacement, partial
read errors, write-disabled behavior, native app loader and verified boot
regressions passed. All five firmware variants built; optional networking
variant skipped because local credentials are absent. Read-only candidate
SHA256 a661a64f97a04fba22e91e7d7f70b0bb7933e1215264fb9c05f2bf5dec53121a.
Previous physically verified firmware preserved in Gizmo-recovery.
New candidate not installed. No changes to CPU clock or Y.

## Faster paced RIA trial 1

Owner reported cached firmware booted EhBASIC on physical hardware;
post-flash checksum not independently checked. Cached image preserved as
Gizmo-recovery/gizmo-ria-a661a64f-cache.uf2. Separate fast1 firmware
compiled with 1-us settling delays and unchanged data hold, verified
GPIO sequencing in both profiles (128 cases each). Candidate SHA256
3820f61dbe62317b02022424b764f418707474dfd6ca624d11e59392bfff5355.
No installation yet. Read-only storage, no free-running clock, no changes
on Y; actual hardware speed and stability remain to be qualified.

## Hardware-paced PIO trial 1

Owner reported fast1 boot and BASIC loop successful; image readback still
outstanding. Preserved fast1 in Gizmo-recovery. Implemented a single-SM
bounded PHI2 burst, one cycle through verified boot and up to 32 SRAM
cycles during runtime, with synchronized register servicing. 33,824
source-instruction model cases passed, along with paced bus, divider,
decode, core, console and storage host-service tests. Separate compiled
read-only candidate SHA256
8398fa83a2ce9f4571c3d25524fde782ce7ad3d915ac2e678873a9ed21e213a9.
Not flashed or hardware-qualified; no changes to Y.

## PIO profile 2

Owner reports PIO1 ran EhBASIC. PIO2 doubles SM rate to 16 MHz,
with the same instruction stream and nominal 500 ns minimum waits.
Model: 611.0 kcycles/s SRAM-only, excluding host stalls. Tests passed;
built candidate 57fa8fece907daedeba169737ebdf52e8687bde2fb7a3e045761d294645e144c,
not installed. PIO1 recovery preserved.

## VGA compute worker trial 1

Implemented core1 bounded compute worker with 64 KiB private arena, eight
operations, forward-only IPC and 65C02 mailbox/SDK/demo command. Host
operation/framing tests and native kernel regression passed; paired VGA
and PIO1 RIA images compiled. The reverse link is not yet electrically
qualified, so results are shown on VGA only. No physical test or writes to Y.
RIA SHA256 707958399cb6bc5392e67f5d33012c547d398869d22a506926552b75f75c69f6.
VGA SHA256 f26cf96266066060a2878ef96705c6f89ed8eb4bf29eca1b12284b4cfbe6d186.

## Coprocessor return trial 2

Owner reported the coproc1 hardware demo good; firmware readback deferred.
Saved both coproc1 recovery images. Implemented conventional TX4/RX5
reverse UART result framing, one outstanding job, matching and timeout,
SDK fetch and cpget shell command. Reference pin definitions checked;
physical return link still unqualified. Host tests and native kernel
regression passed, both images compiled. RIA uses PIO1 and read-only Y.
RIA 977b553df720d548a58978a05dde16ab698654056d0bb9f3f7453ac91a4089f4.
VGA 198499221794dea03a852f33ba582af51f74a458cfb85deae2cccd5148066b42.

## EhBASIC coprocessor adapter

Owner confirmed coproc2 multiplication round trip on hardware. Added
optional USR(x) square via existing FMUL service, no firmware change.
Separate 10734-byte EHBACC.BIN SHA256
5823643808666c777bca681a6e81c4187210f52ec90dacb4b7e663613d70373c.
Default interpreter rebuild remains byte-identical to previous tested
5ae5191c2d38a9a263b821912a312fc9b758ae9cc2c651d694914997cad21ee9.
Actual interpreter and C worker tests passed, including normal/negative/
fractional/zero, nested expression, overflow, underflow, string rejection,
timeout and shell restoration. Physical UART latency not modeled.
Y not mounted; no media changes. Local only pending license review.

Owner authorized local installation of EHBACC.BIN to Y. Confirmed Y UUID,
created LANG/EHBACC.BIN exclusively, read back exact bytes and verified the
unchanged original interpreter hash. Ejected Y. Physical BASIC test pending.

## Extended native application collection and networking trial

Inventory: original PICO6502 4 GB drive read only, 251 visible files;
Y pre-layout backup also inspected. See docs/LEGACY-PORTS.md.
Six new standalone applications and NETCTL built and staged with SHA256
manifest in build/extended-apps. All loader, application, mailbox UI,
credential validation and coprocessor host regressions passed.
Optional outbound-only Wi-Fi/DNS/TCP RIA candidate compiled, PIO1,
coproc2, USB storage read-only; SHA256
29757b91a17c79ea3f360ceb6ba88c89f7defc32ab09d79f0004501b916bbcfe.
Physical network untested. No TLS/SSH implementation. Existing RIA
recovery preserved. Y not mounted; no removable media changes made.

Installed all seven staged extended applications on UUID-confirmed Y,
verified each SHA256 and the unchanged EhBASIC/EHBACC/FORTH binaries.
Created DEMOS and NET directories; no overwrites. Y safely ejected.
NETCTL requires the separate netclient1 RIA firmware. Original PICO6502
volume was not modified by the installation.

Owner reported FROG.BIN working on physical Gizmo. Network trial:
owner-reported Wi-Fi/DHCP, DNS/connect and local TCP test success;
Mac observed 2/2 ping replies and accepted the Gizmo TCP connection,
received 7 bytes (not exact expected HELLO match). Local listener closed.
Manual HTTP send unsuccessful; built separate HTTPGET.BIN to automate
connect/request/receive on the existing firmware. Model tests passed;
physical HTTP not yet tested. Staged NET/HTTPGET.BIN; Y not mounted.

HTTPGET.BIN installed on UUID-confirmed Y, exact SHA256 readback
verified; NETCTL unchanged. Y safely ejected. Physical HTTP test pending.

## Physical HTTP milestone — 2026-12-05

Owner reported HTTPGET working against example.com on physical GizmoOS.
Wi-Fi, DHCP, DNS, outbound TCP and plain HTTP retrieval are now
owner-confirmed. Mac independently observed ICMP and local TCP acceptance;
exact HTTP response was not captured. HTTPS and SSH remain unimplemented.
No new firmware or media changes for this documentation milestone.

## HTTPS trial candidate

Built optional TLS 1.2 firmware gizmo_ria_tls1 and native HTTPSGET.BIN. Actual Mbed TLS host loopback verified encryption and rejected incorrect hostname, unknown CA, expired certificate and missing clock. 65C02 app and existing regressions passed. Firmware hash b523d21a43016ce4eaba92f7f844b2a29b9e4f0bbf6bdf21b3a9d2674768ccff; app hash 808464ca9fe04016634cd567b07938cd4bcf1ccf852f3496fa86d475f50da256. Working netclient1 recovery preserved. Y absent; not installed or flashed. Hardware TLS, browser, SSH and cross-platform authenticated link remain pending. See docs/TLS-CLIENT.md.

Owner reported manual RIA tls1 flash completed; BOOTSEL volume disappeared, firmware readback not independently verified. HTTPSGET.BIN installed on UUID-confirmed Y and SHA256 readback verified; NETCTL and HTTPGET unchanged. Y safely ejected. Physical HTTPS test pending.

## Wi-Fi join timing and diagnostics (tls2)

Physical tls1 join failed repeatedly; netclient1 recovery also initially failed, then owner confirmed association and HTTP recovered, with Mac ICMP replies. A second tls1 trial failed. Cause not established. Verified recovery firmware identity and retained both previous UF2 images. New 60-second per-attempt association/DHCP deadline, one retry with 2-second cooldown, no retry on authentication rejection or synchronous driver failure, temporary join credentials wiped on terminal result or explicit leave. NETCTL status distinguishes association, DHCP, authentication, missing SSID, timeout, init and driver errors. Policy tests, full bus model and host TLS tests passed. Built separate tls2 candidate SHA256 70b8aad4479d3136a8e6ebb7355e725982a71d22dd18f26400830f3951396e9c. Physical qualification pending; no new flashing or Y writes.

## TLS3 trust anchor correction and TesseraGrid staging

Owner confirmed tls2 Wi-Fi and plain HTTP; Mac verified ICMP. HTTPS returned 0x17 with TLS error -9774 (unknown signature algorithm/OID). Reproduced against the actual firmware trust store on host. Removed the SHA-1 self-signed DigiCert Global Root CA and enabled SHA-384 explicitly; no relaxation of certificate verification. All four remaining pinned roots parse, TLS setup succeeds, and host encrypted HTTP and negative verification tests pass. Built tls3 UF2 SHA256 09edbea98c5fcd01567024e41f0ff056d95ef54069326f87ace2d5484399faa1. Native TesseraGrid glider/shell-return test passes; staged APPS/TESSERA.BIN (681 bytes, SHA256 dda9571ae87d1e213479293343a705e3e75d08658952b5dbbdc8f15d99fb335e). Y installation and physical tests pending.

## TLS4 public trust anchor and hardware TesseraGrid

Owner confirmed native TesseraGrid runs on physical Gizmo; primitive 8x8 Life implementation. Y installation was byte-verified; initial eject was blocked by Spotlight, then the mount disappeared. Networking binaries unchanged. TLS3 hardware screenshot showed Wi-Fi up, DHCP complete, link 3 rc 0, TLS error -9984 flags 0x08. Mac inspection confirmed example.com serves an SSL.com TLS ECC Root CA 2022 chain. Extracted the self-signed root from the macOS system root keychain and pinned SHA256 c32ffd9f46f936d16c3673990959434b9ad60aafbb9e7cf33654f144cc1ba143. All five roots parse. Host Mbed TLS verified the actual example.com chain/hostname and encrypted HTTP response; local positive and negative certificate tests passed. No verification weakened. Built TLS4 UF2 SHA256 0743ea45e11f66c3f3fbbc4d4e09f9e3323fd0e7828801fc73c25e3601aae7ee. Physical TLS4 test pending.

## Physical HTTPS milestone

Owner reported successful HTTPSGET on physical GizmoOS with TLS4 after flashing the candidate and joining Wi-Fi, using example.com and owner-supplied UTC epoch 1796507453. Host TLS4 tests previously verified the same hostname and chain and encrypted HTTP; physical response transcript not independently captured. TLS4 candidate preserved in recovery with byte-identical SHA256 0743ea45e11f66c3f3fbbc4d4e09f9e3323fd0e7828801fc73c25e3601aae7ee. Limited CA store, TLS 1.2 only; broader hardware qualification pending.

## RP2350-only hardware scope and offline RIA

Owner requested a separate RIA build for Pico 2 (non-W), and explicitly excluded original Pico/Pico W (RP2040) machines. Added board guards and firmware/build-ria-pico2.sh. Offline RIA uses the same native kernel, USB keyboard, read-only FAT, PIO1 and coproc2 protocol, without network/TLS libraries. Picotool confirms pico2/RP2350 and gizmo_ria_pico2_offline; UF2 SHA256 5d57f752c25685edc3dc835731aa1691036a6b470cd2d1272e32ca2660605c24. Negative configure tests rejected pico, pico_w and Pico 2 wireless; symbol audit found no wireless/TLS implementation; native bus-model and TesseraGrid tests passed. Physical non-W qualification pending. Existing TLS4 firmware and recovery image unchanged.

## Native TesseraGrid 0.2

Expanded from 8x8 to 36x22, with two rules, two boundaries, editable cells, continuous play, relative speed, decimal counters and five pattern types. Native model verified against reference Life generations, including wrap/corner behavior, HighLife, play/pause, editing, patterns and shell return. Staged replacement in build/tessera-0.2/APPS/TESSERA.BIN; extended collection staging now uses a versioned directory to preserve the previous candidate. No media mounted or changed. Physical 0.2 test pending.

## Multimedia foundations

Added independent 320x240 indexed drawing engine and eight-voice 32 kHz stereo synthesizer with host tests. Native RP2350 object compilation and sanitized host tests passed. See docs/MULTIMEDIA.md for resource and hardware integration gates. No new physical graphics/audio service, firmware image or device change yet.

## VGA gfx1 candidate

Owner confirmed the original 8x8 TesseraGrid runs on physical Gizmo. Later inspection of Y established that this was not the 36x22 build. Physical 0.2 testing remains pending. Added separate 320x240 indexed RGB dithered graphics firmware and native acknowledged drawing protocol, palette, geometry, sprites, bitmap text, present and console fallback. Added branded boot splash and native GFXDEMO. C raster tests, existing coprocessor and native 6502 model tests passed. Candidate SHA256 7a98a39fc35a8bcedcd1e21c6041b8b272d75a814c506fd74388aede921b7922. Prior coproc2 VGA verified and preserved. Actual scanout, colors and performance remain unqualified. RIA TLS4 unchanged.

## Persistent Wi-Fi candidate

Added opt-in Wi-Fi profile journal and native NETPREF utility. Save only after successful join, boot auto-join, temporary disconnect, reconnect and forget. Plaintext local flash requires explicit confirmation. Guarded two-sector layout, CRC, verified write and tombstone; mock flash tests covered foreign data, overlap and torn/failed writes. Native application confirmation and credential scrubbing tests passed. persist1 RP2350 build SHA256 385783466c6b8000ea8bbb53bce645210b3ac68f8643ffb33050374743f6226e. Actual cold-boot and flash programming tests pending. Original TLS4 and VGA gfx1 images preserved.

## Stereo audio output candidates

Added optional RP2350 RIA PWM stereo audio driver and native SOUND test. Eight-voice synth and mailbox model tests pass. Combined media1 Pico 2 W firmware compiled with TLS4 and persistent profiles; SHA256 c3e7a7dd151b2e3282599380239176eb4d618e6d91cc30fbb642401866769a94. Also built separate Pico 2 audio1 offline candidate. Actual audio, PWM filtering, latency and concurrent peripheral performance need physical testing. Staged GFXDEMO, NETPREF and SOUND together in build/multimedia-trial. No device flash or media change performed.

## media2 persistence layout fix

Owner reports gfx1 boot splash works with visible screen flashing (accepted for this stage), native graphics demo works, and media1 ordinary Wi-Fi works. media1 profile reports blocked. Read-only examination of the original stock RIA recovery snapshot found 256 occupied bytes in the last sector (0x103ff000); 0x103fd000 and 0x103fe000 were fully erased. media2 relocates the journal to those two preceding sectors, retains refusal to overwrite unknown contents, and tests preservation of the occupied final sector. Explicit save can rejoin from an active connection; credentials are saved only after successful association and DHCP. Host profile/flash and network protocol tests pass; media2 build SHA256 de4516114c899b9063e770f01560613757d1d0df23c13fb779b7597d3adece10. Current physical contents of the new sectors and cold-boot reconnection remain unverified. media1, TLS4 and VGA images unchanged.

## gfx2 Pico/OS-style splash

Ported the approved Pico/OS artwork into the VGA splash, retaining all 48
source palette entries with the current spatial-dither scanout. Initial
frame is rendered before DMA starts; static artwork is not rewritten.
Host raster and native GFXDEMO tests passed; separate gfx2 UF2 built,
SHA256 f79e35f859583f839bbfa2607c0ff7ec778bfb317165686e9fd6e3f8e999fdaa.
Known-good gfx1 preserved. Physical splash and screen flashing need
retest. RIA media2 profile test is pending.

## media3 boot Wi-Fi timing

Owner confirmed media2 saved profile survived reboot and manual saved-profile reconnect worked; initial automatic join failed. Deferred boot join and bounded backoff policy added; host network, profile, and multimedia tests passed. media3 UF2 SHA256 f01c01a94449ba83ec6a4a6b8192a6e63d2c2392f673e2d88da551fc8f3d4b9b. Cold-boot autojoin remains unverified.

## Owner-approved media3 and gfx2 — 2026-12-05

Owner reported successful automatic reconnection after media3 flash.
Earlier media2 tests confirmed persistence and manual saved-profile reuse.
Owner also approved the Pico/OS-style gfx2 splash for this stage, with
further cosmetic improvements deferred. Reports are owner observations,
not independently captured hardware logs. Physical reset splash replay
and genuine progress stages are still pending.
TESSERA2.BIN (3883 bytes, SHA256
9ee5ea124976bdef464184ff8da6387c7de68c68819a0391cab69a24cc7b101d)
was installed alongside the original 681-byte TESSERA.BIN on Y,
verified and ejected. Next physical gate is the expanded native app.

## TesseraGrid native graphics 0.3

Owner confirmed the installed text-mode TESSERA2.BIN runs on hardware.
A separate graphical app reuses the 36x22 Life rules and patterns, with
dirty-cell rectangle rendering, acknowledged drawing jobs, counters,
keyboard editing and shell fallback. Native FAT-loader and actual C
graphics-service tests passed, including framebuffer checks against
the simulation. TESSERA3.BIN staged in build/tessera-0.3, SHA256
10123e528a350cb7883555f8e5927892daeb76a1cb90083d69dd83b9b6e4a548.
Physical graphics test pending; no media changes.

## gfx3 and platform research

TesseraGrid 0.3 was installed to Y with checksum verification, previous
applications unchanged and safe eject. Owner reported graphics flashing.
gfx3 uses compressed sync and physical double buffers; raster and
graphics tests pass. UF2 SHA256
c2af5e586580c622b5e3d8a82408cef07afdae3758af03ffd9e84e7d0f7f7647.
Physical stability not yet qualified. Original RP6502 drive inventory
and official hardware, SDK, API, terminal, VGA/RIA and emulator
documentation informed docs/NATIVE-ECOSYSTEM-ROADMAP.md. No reference
application code or assets incorporated, original drive untouched.

## media4/gfx4 reboot coordination

Owner reported reset button not working; whether RIA physically restarts remains unverified. Added validated boot notifications and actual phase indicators. Host IPC partial-frame recovery, raster, graphics, native graphical app, Wi-Fi policy and profile tests passed. New RIA SHA256 e8deb22b728519a47beaff078bf81c2ee8532880601c1b932d232d1d500fd2d5; VGA SHA256 3a0be273178952a5be8df260458669025c0551be612f45776d0d3e460ba8ab0c. Previous media3 and gfx2/gfx3 preserved. Physical reboot and display stability need testing.

## 2026-12-05 multicore Life, reset and display increment

Life acceleration is now a real, tested worker operation rather than a
proposal. `CP_LIFE_CAPS` (10) and `CP_LIFESTEP` (9) are implemented in
[firmware/common/coproc.c](firmware/common/coproc.c) with a packed
row-major bit grid, disjoint arena source/destination ranges, a documented
bit order, wrap/fixed boundaries, Conway and HighLife rules, and full
validation before any arena write. Results carry population, changed-cell
count and an FNV-1a hash of the produced rows so a caller can reject a
truncated reply. Older workers answer status 2 and clients must keep their
own engine.

Evidence (all host, no hardware): `sh tests/coproc.sh` (glider, blinker,
block, lightweight spaceship, corner wrap, HighLife, padded stride, dense
pseudo-random grids, 14 malformed cases with an untouched-arena check,
against an independent per-cell reference) and
`sh tests/busmodel.sh` including the new `tests/busmodel/life_test.py`
(capability handshake, same reference agreement through the 65C02 mailbox,
legacy-worker refusal, timeout recovery).

TesseraGrid 0.4 adds an opt-in VGA engine with the 65C02 as the
authoritative fallback: capability probe at startup, `V` toggle, `C`/`V`
in the status line, population cross-check before committing a generation,
and automatic reversion on any refusal, mismatch or timeout. The new
`TesseraGrid-GizmoOS/tests/tessera_accel_test.py` covers accelerated
generations, wrap/HighLife, pattern stamps, cursor edits, refusal fallback,
population mismatch and a legacy worker. Measured in the model: 52 064
cycles per CPU generation versus 59 165 for the accelerated path (+13.6%),
so the 36x22 board is explicitly *not* faster; see
[docs/COPROCESSOR.md](docs/COPROCESSOR.md).

Reset: the USB keyboard host latches Ctrl+Alt+Del once per press and keeps
it out of the text queue (`tests/keyboard.sh`), and the RIA now re-runs the
whole load/verify/release sequence from a reset-held state, announcing
`IPC_BOOT_START` so the VGA drops its session and any stale core 1 result
(`vga_cp_reset`). Requests are only honoured between service calls, so a
storage or flash transfer can never be interrupted. This is
compile-verified and model-reasoned only; no physical chord has been sent.

Display: the double-buffer swap now requires 128 bytes (about 17 us) of
slack on every plane instead of 32, records presented and deferred swaps
through `scanout_stats`, and the frame-boundary reasoning is documented in
[firmware/vga/scanout.c](firmware/vga/scanout.c). Flicker is still not
characterised on hardware: tearing, pixel drift, sync loss and power/signal
problems remain indistinguishable without a captured signal.

Candidates built but not flashed:
`build/firmware-rp2350-vga-lifecore1/gizmo_vga.uf2`
(`gizmo_vga_gfx5`, SHA256 `0575c1dde7b3a1c7d0b8a6a8e57e3f9534a8558bac9a8ce9896668c736810f9b`)
and `build/firmware-rp2350-ria-lifecore1/gizmo_ria.uf2`
(`gizmo_ria_coproc2`, SHA256 `b8b58abd6e617336b61f2d59993c550ec6f94e6ad5a52bd5403aa296658bc071`).
Limitation to disclose: an earlier cleanup removed the untracked `build/`
tree, including the previous gfx4/media4 UF2 artifacts quoted in the
handoff; the gfx3/media3 and other recovery images in `~/Gizmo-recovery`
are untouched, and the previous source revisions remain in git.

## 2026-12-05 P2 increment: undo, transforms and a larger catalog

TesseraGrid 0.4 now carries the editing features the handoff asked for
short of file I/O:

- **Undo.** Every board mutation (step on either engine, pattern stamp,
  clear, cursor edit, transform) snapshots board, generation and
  population, so `U` restores exactly what was on screen and pauses. It is
  single level and idempotent; a second press cannot walk further back.
- **Rotate and mirror.** `[` and `]` rotate the 13 × 13 area centred on the
  cursor; `X` mirrors it. That window is the size of the pulsar, so every
  built-in pattern can be reoriented. The window is copied to a scratch
  buffer first, so a transform never reads cells it already overwrote, and
  an operation within six cells of a board edge is ignored rather than
  clipped.
- **Catalog.** Beacon, acorn and pentadecathlon join glider, blinker,
  lightweight spaceship and pulsar. The on-screen help is regenerated to
  list the new keys.

`tests/tessera_accel_test.py` checks undo semantics, all three transforms
against an independent window-rotation reference, the four-turn identity,
the edge refusal, the help text itself, and that an edited board still
steps correctly on the VGA worker. Text and graphics app tests still pass.

Not done yet in P2: save/load and screenshot export both need writable
storage, which is a separate unqualified path (read-only storage is the
current hardware-qualified configuration); mouse and gamepad need HID
event delivery beyond boot-mouse-less keyboard. Both remain open.

TESSERA4.BIN is now `00576a004442f65d4690b2c0dbd0232543bb7ea9488579072001922c3b498aa8`;
TESSERA2.BIN is unchanged at `9ee5ea12…`. Nothing flashed.

## 2026-12-05 display diagnostics and the flicker question

The owner's remaining report is flicker, and the handoff requires deciding
whether it is tearing, pixel drift, sync loss or power/signal before
changing the scanout again. That decision needs evidence the firmware
currently cannot produce, so this increment adds it:

- `GFX_SELFTEST` (0x4A) draws a deterministic reference image — eight
  vertical bars then four solid quadrants — into the back buffer. It reaches
  the screen through one acknowledged `GFX_PRESENT`, so the image itself is
  never assembled on screen.
- `GFX_STATS` (0x4B) returns display counters through a platform hook: swaps
  presented, swaps deferred, the PIO `TXSTALL` bits (a starved pixel
  stream), and the spread of the three planes' scan offsets (colours
  drifting apart). A build without a provider refuses, so a caller cannot
  mistake "no telemetry" for "zero faults".
- `apps/native/gfxcheck.s` packages it as one command: draw, present, press
  a key, read the numbers.

Host evidence: `sh tests/gfx_service.sh` (reference image pixels, telemetry
passthrough, refusal, argument validation) and the new
`tests/busmodel/gfxcheck_test.py` inside `sh tests/busmodel.sh` (image in
the presented buffer, formatted report with and without a provider, and a
refused selftest that must exit without presenting or unbalancing the
65C02 stack). docs/HARDWARE-TESTING.md explains how to read each counter.

Limitation: none of the counters have been observed on hardware, and a
clean reading does not rule out an analogue cause. The gfx5 VGA image was
rebuilt with the diagnostics (`3f030beb…`, later commits rebuild it again);
no image was flashed.

## GFX5 hardware and combined RIA candidate — December 5, 2026

Owner reported HELLO.BIN printed its greeting on media3 RIA. HELLO.BIN
and GFXCHECK.BIN were installed on Y with checksum verification; nine
existing applications were preserved. GFX5 was flashed and verified
twice; the previous gfx4 was backed up and independently verified.
Owner reported the quick graphics test was all good. No exact counters
or extended stability evidence were captured. RIA remains media3.

Combined RIA built from 4a12b74 with keyboard, read-only storage, PIO1,
return-capable coprocessor, Wi-Fi client, TLS, profile persistence and
audio enabled. Arm GNU 14.3.1 was used; the Homebrew toolchain lacked
libc. Candidate build/ria-media-life-gcc14/gizmo_ria.uf2, media4,
SHA256 c35c11c99e11e36139e44d445766d4cd2143e62076d3f1a6a2b16bb266d617b3.
Busmodel, coproc, graphics, keyboard, network client, profile and TLS
tests passed. No flash performed; inbound diagnostic server is off.

The recorded P2 application source was absent from 4a12b74. Restored
the reproducible graphical app build and regression test, implemented
one-level undo and opt-in VGA Life engine with capability, reply
length and population checks. Legacy/refused/mismatched worker paths
fall back to the CPU. The graphical test passes against the actual C
worker. Rotate/mirror and extra patterns from the earlier note have
not yet been recovered or reimplemented; physical test pending.

## GizmoLink — December 5, 2026

Implemented a shared-Wi-Fi authenticated development listener, bounded
volatile upload, SHA-256 sealing, native runram loader and captured
console results. Fresh challenge randomness replaces the former
clock-derived nonce. The real C service and 65C02 model executed the
SDK greeting, checked the loaded image, returned to the prompt and
tested local keyboard interruption. Existing bus, Life, graphics,
network, profile, TLS, protocol and keyboard suites passed. Firmware
gizmo_ria_link1 built with all media features enabled, read-only USB,
and a private local pairing key. No physical flash or live authenticated
session yet. Mac received ICMP replies from the previously verified
Gizmo address; the old firmware refuses the management TCP port.
See docs/GIZMOLINK.md for limits and qualification.

## GizmoLink physical qualification — December 5, 2026

RIA chip d98bf77ccca0054d: media3 recovery verified before writing;
link1 image b0d7c174b9b50d07dbe8da3c6bd8c94ea42a3d6a1431cceae5ced05d73962f05
flashed and independently verified. Owner power-cycled. Mac authenticated
at the previously recorded DHCP address 192.168.1.210; device reported
link1, shell ready and read-only storage. Initial association took time;
25 ms client pacing occasionally hit the device command gap. Mac client
now waits 250 ms from the last successful response. Wirelessly uploaded
61-byte hello.bin, matched SHA-256
5ca71ef8e3a48402adb3f1baba2d331a3fa5f1a64b4245204e7fef9ee2b44def,
executed it through runram, captured the greeting and gizmo> prompt, and
received the explicit return-to-shell result. No USB media writes or OTA
firmware updates were performed. VGA was unchanged. Private pairing key
and paired firmware remain local; do not publish either.

## HB Link applications — December 5, 2026

All six message directions passed on physical Mac, Pico/OS 3.0.0 and
Gizmo/OS link1, using the optional Mac relay. Pico/OS HTTP returned
an empty response when the headers and body were sent separately;
the relay now writes the complete small HTTP response together.
Physical shared tally advanced Mac -> Pico -> Gizmo to revision 3,
value 3. Physical tic-tac-toe Pico cell 1 -> Gizmo cell 5 -> Mac
spectator confirmed revision 2 and matching board. Host tests cover
all pairings, three-player Nim, shared 8x8 Life, notes, counter,
revision conflicts and invalid moves. Dedicated Pico/OS hblink command
compiled on its isolated branch; not flashed. No persistent install,
direct peer socket, graphical TesseraGrid synchronization or OTA yet.

## HB Link Desktop and FileShare — December 5, 2026

Tk desktop smoke test passed: messaging, tic-tac-toe move, Life cell,
512-byte synthetic binary upload/download and SHA-256 verification,
exclusive output creation, and clean shutdown. File protocol host
tests passed all six ordered node pairings with invalid offset,
premature seal/read, occupied slot, and unsafe filename rejection.
Physical Pico/OS upload -> Mac digest -> Gizmo/OS hex read passed for
12 binary bytes (including NUL and high-bit bytes), digest
c3a8529fe7cb92cfcf3e060e7291cee8a9e5075e757866cee21c962746574d84.
No device disk writes, native filesystem transfer UI, peer-to-peer
listener or OTA implemented in this increment. Existing firmware intact.

## Verified file exchange and package deployment — December 5, 2026

Read-only wireless Gizmo/OS export of /APPS/HELLO.BIN passed:
61 bytes matched the SDK original and SHA-256
5ca71ef8e3a48402adb3f1baba2d331a3fa5f1a64b4245204e7fef9ee2b44def.
GPK validation and explicit volatile deployment passed with the same
native application. Invalid hashes, truncated and oversized packages
are rejected in host tests. Binary HTTP endpoint tests pass.
Pico/OS hbput and hbget compile; existing 1692 host checks pass.
The new Pico/OS commands are not yet physically tested. Neither
device's installed firmware or storage was changed in this increment.

## Distributed Life work units — December 5, 2026

Eight-column packed stripes with halos, Mac coordinator, Pico C worker,
native Gizmo/OS VGA worker program and bounded Wi-Fi job/result protocol.
Host tests pass 1000 partition cases, 256 cluster generations, native
bus model and stale/duplicate job handling. Pico/OS builds and passes
1700 host checks. Physical worker execution still pending: Gizmo/OS
reports shell busy (launch refused); Pico firmware not yet flashed.

Physical three-node Life generation 1 passed after Pico/OS flash and
Gizmo shell readiness: 0004080e00000000 -> 00000a0c04000000, exact
match, 35.243 seconds including orchestration. No speedup claim.
