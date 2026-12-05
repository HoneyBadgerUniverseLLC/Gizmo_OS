# GizmoOS multimedia development

Honey Badger Universe LLC

RP2350 only. Keep the working TLS4 RIA and coproc2 VGA images as recovery references. Both RIA editions must retain the same native application ABI. Hardware changes require separate candidates and physical tests.

## Implemented foundations

- VGA-side 320x240, 4-bit indexed canvas: 38,400 bytes, 16 configurable RGB555 palette entries, pixel, fill, clipped rectangle, bounded line and transparent 1-bit sprite primitives. No scanout integration yet.
- RIA-side eight-voice stereo synthesis at 32 kHz: square, triangle, saw and seeded noise, phase accumulators, note duration, attack/release, pan, volume, master gain and mute. No PWM/DMA output yet. CPU usage and jitter have not been measured.
- Both modules compile for RP2350 Cortex-M33. Host tests exercise bounds, malformed parameters, palette, sprite transparency, note frequency, stereo separation, envelopes and mute.

Run `sh tests/multimedia.sh`.

## Hardware integration gates

1. VGA: keep the current 640x480 monochrome 80x30 text fallback. Develop separate color scanline DMA output, mapping RGB555 onto GPIO6-10 and 12-21 without ever driving GPIO11. Start with doubled 320x240 indexed pixels. Budget SRAM for two canvases (76,800 bytes), scanline buffers, sync, text, stack and the existing coprocessor arena. Do not allocate a full 640x480 RGB555 frame (614,400 bytes exceeds RP2350 SRAM). Measure DMA timing, frame underruns and core contention before advertising a mode.
2. Versioned display service: capability query, checked coordinates, mode selection, palette, fill, line, rectangles, sprites, tiles, text, clipped blits and frame presentation. Initially use bounded UART packets with acknowledgements and backpressure. Reserve independent opcode ranges in XRAM and IPC; do not collide with storage, coprocessor or network. Implement higher bandwidth PIX link only after timing and pin direction are verified. Provide a native SDK wrapper and graphics demo. Restore console on exit and on link faults.
3. Audio: verify manifold audio circuitry at GPIO27/28. Route stereo samples through independent PWM/PIO/DMA output with a bounded sample buffer and neutral DC level; keep mute on boot and app exit. Check allocation and IRQ conflicts with the bus and Wi-Fi, buffer underruns, sample timing and audible output. Do not assume a host-generated waveform is physical audio. Provide a tone demo, original test melody and tracker-style playback.
4. Input: extend TinyUSB for mouse and supported gamepad descriptors without disrupting keyboard and storage. Provide keyboard fallback, bounded input events, clipping and hotplug handling.
5. Applications: upgrade TesseraGrid to palette graphics, scalable cells, mouse editing, optional sonification, saved patterns when safe writable storage is available, and authenticated TesseraLink peer exchange. Add sprite and audio demos, games, GUI widgets and editor support. Preserve the text-mode version for offline and recovery use.

The proposed hardware ABI is not yet implemented. No new RIA/VGA firmware was flashed or deployed.

## VGA gfx1 hardware candidate

Separate RP2350 VGA firmware. Uses synchronized PIO state machines and
eight DMA channels for three 1-bit RGB planes and two-bit sync, at the
existing 640x480 timing. RGB555 palette entries are approximated using
2x2 ordered dithering, not full 15-bit pixel output. 320x240 indexed
double-buffered logical canvas; physical scanout is continuously updated
row by row, not a guaranteed tear-free page flip. The color channel order,
synchronization, DMA starvation and actual frame behavior require physical
test. GPIO11 remains input. VGA core1 coprocessor operations unchanged.

Graphics jobs use the existing acknowledged coprocessor transport:
0x40 caps, 0x41 mode (0 text, 1 graphics), 0x42 clear, 0x43 pixel,
0x44 rectangle, 0x45 line, 0x46 palette, 0x47 sprite, 0x48 present,
0x49 text. Coordinates signed little-endian 16-bit; dimensions unsigned.
Text args x,y,scale (1..3),color,printable ASCII. Console output automatically
restores text mode. A branded boot splash is shown until first console bytes.
No simulated loading percentage. Native GFXDEMO.BIN exercises this service
and returns on a key; tests include older VGA refusal and matched ACKs.

Host graphics/raster tests and RP2350 firmware build passed. Physical
qualification is pending. Keep the known-good coproc2 VGA recovery image,
and do not reflash RIA for the VGA trial.

## RIA media1 / offline audio1 candidates

Eight-voice stereo synthesis is connected to PWM GPIO27 (right) and GPIO28
(left), using the board's documented audio outputs. The two PWM slices are
started together at approximately 32 kHz. First valid note enables the
output, idle duty is neutral, note length is capped at ten seconds and a
repeated sample overrun mutes the voices. Audio is not initialized at boot.
Flash profile writes explicitly mute audio first. The PWM carrier, filtering,
sample timing, IRQ latency and interaction with bus, USB and TLS need physical
qualification. This is a bench candidate, not a claim of audible quality.

Mailbox commands 0x50 caps, 0x51 note, 0x52 mute, 0x53 master gain, 0x54
status. Note request: length 14, voice, waveform, frequency millihertz LE32,
volume, pan, duration ms LE16, attack LE16, release LE16. SOUND.BIN tests
three triangle voices and explicit mute. Synth and native mailbox model
tests passed. General automatic audio cleanup on arbitrary app exit, PCM,
tracker, volume persistence, mouse support and higher-performance scanout
remain development work. media1 includes opt-in Wi-Fi profile support.

## VGA gfx2 splash refinement

Reuses the approved Pico/OS cosmic honey badger artwork (160x90, 48-color
palette) at 640x360 physical resolution, followed by a GizmoOS title and
Honey Badger Universe LLC status band. Initial RGB planes are populated
before starting DMA; static splash buffers are no longer rewritten.
The first console output still restores text mode. There is no fabricated
progress percentage. Real stage progress needs a later RIA/VGA protocol
extension. The screen flashing observed on gfx1 is not considered resolved
until the gfx2 physical test.

## VGA gfx3 stability candidate

Owner reports severe flashing in gfx2. gfx3 compresses sync into 1575
PIO run words (6300 bytes instead of 105000) and uses two complete
RGB scanout frames. The renderer does not write the DMA-owned frame;
reload pointers are armed away from the frame boundary, and the old
frame is reclaimed after all RGB readers enter the new one. Graphics
PRESENT acknowledges after swap is armed, not physical display.
Host tests compare all 420000 sync positions and swap-window guards.
The hardware uses separate RGB PIO streams: stalls and sync drift
are still possible and must be measured physically. BSS is 476712
bytes; linked successfully. gfx2 recovery preserved.

## Coordinated RIA reboot and VGA splash

The physical RP6502 reboot switch is connected to RIA RUN, not RESB.
See https://picocomputer.github.io/pico.html#reset-and-reboot. Firmware
cannot repair a switch or wiring fault. The previous implementation
did not tell VGA to discard its screen on an RIA-only restart.

media4 sends new version-1 IPC_BOOT_STAGE frames, with a repeated START
announcement for recovery from a partial previous frame. gfx4 resets
its console and pending display reply, shows the original shared
splash artwork, and marks the actual initialization, kernel load,
RAM verification and kernel-start stages. First console output
restores the shell. Repeated identical stage notices are ignored.
Older firmware ignores this new frame type; both new images are needed
for the full behavior. This is not a hardware reset of the VGA board
or its coprocessor arena. gfx4 includes the unqualified gfx3 double
buffer scanout. Actual switch behavior and VGA synchronization remain
to be tested; no electrical changes or new flash layout.
