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
