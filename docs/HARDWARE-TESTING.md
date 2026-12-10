# Hardware testing procedure

Physical validation runs only on the Picocomputer named Gizmo. The separate
PicoCalc is never accessed. Nothing in this phase modifies either Pico's
firmware.

## Identity
Gizmo is identified by exact USB descriptors, resolved at runtime:

- Product: `RP6502 Console`
- Vendor ID: `0x2E8A`
- Product ID: `0x4001`
- Serial number: `278C67AA194403C6`

The PicoCalc serial adapter is `1A86:7523` and must not be touched.

## Before touching hardware
1. Confirm the machine is Gizmo and not the PicoCalc:
   `python3 tools/gizmo_hw.py discover` then `python3 tools/gizmo_hw.py verify`.
2. Confirm no other process holds the serial port:
   `python3 tools/gizmo_hw.py conflicts`.
3. Obtain maintainer approval for the specific build and test plan. No build
   is flashed or run on hardware without it.

## Safety rules
- Never auto-select a serial port; always go through identity verification.
- Never open, read or write any device other than the verified Gizmo path.
- Never overwrite existing user files: run against synthetic fixtures or a
  dedicated test directory, and back up anything that will be written.
- Record emulator and physical results separately; emulator output is not
  hardware validation.
- HB Link host transfers (tools/gizmo_link.py put/upload) are read-only
  refused; enabling them requires separate maintainer approval.

## Running a build (after approval)
1. Build and verify in the emulator first (`cmake --build --preset
   llvm-mos/Release` and `ctest --test-dir build/llvm-mos/release`).
2. Transfer `build/llvm-mos/release/gizmo/gizmo.rp6502` to the verified
   device per the official RP6502 instructions, using a fresh directory for
   any test files.
3. Capture the serial output and compare against the emulator transcript.

## Physical qualification checklist
Record each result separately from the emulator run:

- [ ] `help` lists every command in the registry.
- [ ] `sysinfo` reports the CPU clock, code page, terminal size and caps
      state as observed, and the memory layout as a specification.
- [ ] `uptime` reports a plausible program runtime in seconds.
- [ ] `date` reports the current date and time in ISO-like order.
- [ ] `pwd`, `ls`, `stat` and `df` behave as in the emulator on the same
      synthetic fixtures.
- [ ] `cat` shows file contents with control bytes escaped, and truncates
      oversized files at 4096 bytes.
- [ ] `clear` clears the console and returns the prompt to the top.
- [ ] `mkdir`, `copy` and `rename` succeed on a fresh fixture, refuse to
      overwrite an existing destination, and report collisions; `rm` cancels
      on a non-confirming answer and deletes on `y`.
- [ ] `menu` renders the Contemporary Classic menu and its status bar; `j`
      and `k` move the focus; digits and Enter select; `q` returns to the shell.
- [ ] `browser` renders the file browser, `j`/`k` move the selection, Enter
      opens the focused file or directory, and `q` returns to the shell.
- [ ] `video` selects the 320x240 canvas and `video 0` restores the console;
      `beep` sounds an audible PSG tone and `beep off` silences it.
- [ ] `run` starts a sample application ROM; launching Gizmo OS as the
      launcher returns to the shell after the application exits.

## Recording results
Log the build commit, the verified device path and serial number, the test
inputs, the observed output, and any differences from the emulator run.

## Standalone RIA diagnostic candidate

This is a separate qualification path from the reference SDK userland.
Before any experimental firmware is flashed:

- Confirm the exact Gizmo identity and that the console port is free.
- Preserve the stock RIA recovery image outside the source tree and verify
  its hash and `picotool info` metadata (`pico2_w`, RP2350, RP6502-RIA-W).
- Build the candidate and record its SHA-256 and board metadata.
- Run `sh tests/paced_bus.sh` and `sh tests/busmodel.sh`.
- Obtain approval for this particular candidate and have a physical recovery
  path available. Do not flash the VGA or the separate PicoCalc.

Physical acceptance requires observing safe reset and data-bus ownership,
successful CPU-driven SRAM readback, the native kernel banner and an echo
round trip. A mismatch, timeout, contention or absent banner is a failure;
stop and restore stock firmware if required. Host model tests do not replace
these observations.

### Fast paced profile 1 (bench only)

Configure the separate RIA build with GIZMO_FAST_PACED=ON,
GIZMO_STORAGE_HOST=ON, GIZMO_KEYBOARD_HOST=ON, GIZMO_STORAGE_WRITE=OFF,
and GIZMO_NET_DIAG=OFF. The normal build remains unchanged. Three 2-us
settling waits become 1-us waits; the 1-us falling-edge hold is unchanged.
The nominal explicit waits total 4 us instead of 7 us, excluding all
software overhead. The bus is still paced, not free-running. The mock
checks all 128 address/direction cases per profile; electrical margins
and throughput require physical testing. Keep Y disconnected during
installation and verification. Confirm normal boot, mount, directory
navigation, BASIC arithmetic and a repeated BASIC loop. Restore the
known-working cached RIA image if there is a boot failure or instability.
Do not enable writes for these trials.

### PIO burst profile 1 (bench only)

Configure a separate build with GIZMO_PIO_BURST=ON, read-only storage and
keyboard host enabled, GIZMO_FAST_PACED=OFF and networking disabled.
One PIO SM at no more than 8 MHz controls PHI2. This is the SM rate,
not the CPU frequency. Ordinary SRAM cycles use deterministic waits;
the host requests 1 cycle during reset/load/verification and up to 32
in the runtime loop. The first selected cycle ends the burst. The SM
waits high for the host to supply register read data or acknowledge a
write, samples the bus before falling, then waits at least 8 SM ticks
before returning the final snapshot. SIO releases the data bus before
another request. No free-running clock is enabled. The instruction model
covers all burst sizes and selected positions, read/write and all 32
register addresses (33,824 cases). A 32-cycle SRAM-only burst takes 838
modeled SM ticks including framing; real elapsed time is not measured.
This checks digital sequencing only, not physical timing or signal
integrity. Recovery: previously tested fast1 UF2. Keep Y disconnected
until installation is verified; then test boot, mount, directories,
BASIC arithmetic and repeated loops. All storage remains read-only.

## Life worker, reboot chord and display stability (pending hardware gate)

These tests need the owner present because they flash and reset the machine.
Nothing below has been executed against hardware. The device identity gate
in AGENTS.md still applies before any port is opened.

1. Flash the paired images with Y disconnected
   (`build/firmware-rp2350-vga-lifecore1/gizmo_vga.uf2`, optional
   `build/firmware-rp2350-ria-lifecore1/gizmo_ria.uf2`), then confirm
   `picotool info` reports `gizmo_vga_gfx5`.
2. Run `/APPS/TESSERA4.BIN`. The status line must show `C`. Press `V`; it
   must show `V` and the board must keep evolving correctly through `N`.
   Any silent reversion to `C` means the worker refused a job and the CPU
   took over, which is the expected safe behaviour but should be reported
   with the key sequence that caused it.
3. Repeat with the previous gfx4 image: `accel_ok` must stay zero, `V`
   must do nothing, and `C` must remain, proving the capability check.
4. Reset: hold Ctrl+Alt+Del for one second. Expect the 65C02 to restart,
   the VGA splash to replay and the shell prompt to return. Repeat five
   times, including once during continuous play (`P`). Stale worker
   results must never appear after the prompt.
5. Reset during storage: start a `cat` of a large file and press the chord
   mid-read. The run must either finish the command before rebooting or
   reboot cleanly; it must not corrupt the drive.
6. Flicker: capture the display with a camera at a fixed exposure while a
   dense random board animates (`R` then `P`). Compare against a static
   board. Report whether artefacts are horizontal shifts (tearing), slow
   pixel drift, loss of sync, or brightness variation (power/signal).
   `scanout_stats` can be surfaced over the diagnostic console to count
   presented versus deferred swaps; a healthy run defers only near frame
   boundaries.
7. RUN button: press the board's RUN button once with the console idle and
   record whether the 65C02 restarts, whether the VGA splash replays, and
   whether the RIA USB device re-enumerates. This distinguishes a
   VGA-only reset from a full reboot and settles the open question in the
   handoff.

## Display characterisation with GFXCHECK

`GFXCHECK.BIN` turns the flicker question into something observable. It draws
the firmware's reference image (eight vertical bars, then four solid
quadrants), presents it once, then prints four counters:

| Counter | Meaning | A healthy reading |
|---|---|---|
| presented | completed frame swaps | increases while an app is animating |
| deferred | swaps that had to wait for a safe window | small and not growing per frame |
| pio stall | PIO TXSTALL bits, one per state machine | stays 0 |
| plane skew | spread of the three planes' scan offsets | 0 or a few words, not growing |

Build it with `sh sdk/build-app.sh apps/native/gfxcheck.s gfxcheck 0.1.0`
and copy `build/sdk/gfxcheck.gpk`'s payload as `/APPS/GFXCHECK.BIN`.

Interpreting the result:

- Bars torn along a horizontal seam but counters clean: the swap window is
  still too tight for that frame rate. Raise `SCANOUT_SWAP_MARGIN` and
  compare.
- `pio stall` non-zero: a stream starved, so the pixel or sync output was
  displaced. That is a DMA/PIO timing fault, not a memory one.
- `plane skew` growing: the three colour planes are drifting apart. Expect
  colour fringing on vertical edges in the reference bars.
- Counters clean and the image still flickers: the cause is outside the
  digital path — power, ground, cabling or the monitor's sync recovery.
  Capture with a camera at fixed exposure to tell brightness flicker from
  geometric instability.

An older VGA image prints `n/a` for every counter; that is the expected
refusal, not a fault.
