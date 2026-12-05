# GizmoOS engineering reference and roadmap

Reviewed 2026-12-05. Reference platform documentation and existing
applications inform requirements only. Independent native implementation;
no copying, translation or refactoring of reference program code, art,
music or binaries. Retain GizmoOS ABI, kernel, SDK and original assets.

## Public reference material

- https://picocomputer.github.io/ — platform and developer overview.
- https://picocomputer.github.io/pico.html — RP6502-PICO hardware, reset,
  console, USB, wireless, MIDI, NFC, settings, recovery, PIX physical bus.
- https://picocomputer.github.io/ria.html — CPU reset and clock, registers,
  XRAM portals, HID and audio.
- https://picocomputer.github.io/vga.html — scanline rendering, tiled
  and bitmap layers, palettes, indexed and affine sprites.
- https://picocomputer.github.io/api.html — C library/ABI services,
  filesystem, RTC, device attributes, program loading.
- https://picocomputer.github.io/sdk.html — C/assembly/BASIC, CMake,
  compiler versions, asset packing, memory maps, debugger workflow.
- https://picocomputer.github.io/term.html — console routing, line
  editing, terminal escape sequences.
- https://picocomputer.github.io/fonts.html — glyphs and code pages.
- https://picocomputer.github.io/port.html — portability and resource
  limits, input mappings, saved data.
- https://picocomputer.github.io/emu.html — desktop emulator, debugger,
  scripting and headless tests.
- https://picocomputer.github.io/web.html — browser deployment and saves.

## Hardware and architectural implications

The physical machine has W65C02 and W65C22, 64 KiB main memory and
64 KiB XRAM, with a 32-register interface at FFE0-FFFF. RIA generates
PHI2 and controls RESB; VGA and RIA divide modern I/O between two
RP2350 hosts. The reference CPU clock range is 100 kHz to 8 MHz;
GizmoOS's paced PIO bus is a distinct implementation, not qualified
at the reference throughput. Pico 2 W is required for wireless RIA;
plain Pico 2 remains the offline build. Preserve GPIO11 as input on VGA.
Keep the stock pin map and electrical constraints distinct from stock ABI.
Reference FFE3 is VSYNC; GizmoOS uses it for its own mailbox, so do not
assume stock ROMs run unchanged. Reference ROMs describe reset-time
memory state; GizmoOS applications instead return to its resident kernel.

The reference has multi-layer RGB555 graphics, input for keyboard,
mouse/tablet and multiple gamepads, stereo synthesis, PCM and FM.
These are target capabilities, not claims that GizmoOS implements them.
PIX gives a future high-throughput path for bulk transfers; existing
acknowledged UART jobs remain the compatibility baseline for GizmoOS.

## Delivery order

1. Display: qualify gfx3 stability, add underrun telemetry and
   synchronized scanout; bulk drawing, genuine palette fidelity,
   native tiles and sprites. Test static and dense animated graphics.
2. Input: independent USB HID mouse/gamepad events, hotplug,
   clamped pointer, button transitions and keyboard fallback.
3. TesseraGrid: larger field, pattern catalog/stamping, rotate/mirror,
   undo, save/load and screenshot support; keep existing versions.
4. Platform: settings, RTC, terminal editing/history, device inventory,
   safe file operations, native package management, reboot and recovery.
5. SDK: C library, assembly and BASIC templates, pinned toolchain,
   debugger, automated tests and asset manifests. Build/run from VS Code,
   local emulator and eventually browser deployment.
6. Connectivity: VGA USB CDC serial console, authorized upload/debug
   protocol, authenticated remote console and transfer, text browser,
   reliable time, TesseraLink. No silent TLS downgrade or default
   unauthenticated network listener.
7. Multimedia: original sprites, game audio, sequencer, MIDI, PCM,
   FM synthesis. Later Bluetooth HID, NFC and VIA expansion as qualified.
8. Firmware management: board/role validation, checksummed staged
   updates and recovery; never overwrite foreign flash data.

## Application concepts from the original drive

Read-only inventory: 90 visible .rp6502 files, 85 unique payloads
including assets and demos. No original disk writes. Names suggest
application roles; full runtime behavior still needs verification.

- Life: TesseraGrid (separate native project).
- Paint/palette: graphical drawing studio with tools and undo.
- Mandelbrot/affine: fractal explorer and transformation lab.
- Raycast/paralax: original 3D and scrolling demos.
- Galaga/Raiders/Star Swarms: independent space shooters.
- Tetris/Tetricks/Puzz: original falling-block and logic games.
- Gizmo Edit/TE: text editor and programming workbench.
- Advent/Advent4: interactive fiction engine with original stories.
- Elise: music sequencer with original or appropriately licensed music.
- Wozmon/Smon: machine monitor and debugger.
- Term: terminal emulator and secure network client.
- Gamepad: controller diagnostics and common event ABI.
- BASIC: interpreter and graphics/file integration.

Require independent source, documented provenance, resource budgets,
regression tests and physical acceptance gates for each implementation.
