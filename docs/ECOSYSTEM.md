# GizmoOS ecosystem

GizmoOS is an independent operating system for the W65C02-based RP6502.
The 65C02 runs native applications; the RIA and VGA processors provide
peripheral services. Stock RP6502 firmware is not a runtime dependency.

## Platform development

| Area | Planned capabilities |
| --- | --- |
| Kernel | Native ABI, application launch/exit, memory ownership, errors, interrupts, timers, cooperative scheduling |
| Storage | USB MSC, FAT16/FAT32, paths, directories, files, mount/eject, safe writes and recovery |
| Management | Local package catalog, install/remove/update, dependency checks, system settings, diagnostics and firmware recovery |
| SDK | Assembly and C, native linker/startup, headers, libraries, examples, tests, VS Code tasks, package tooling |
| Display | Text console, color, bitmap modes, fonts, sprites, drawing, window/menu toolkit |
| Input | USB keyboard, mouse, gamepad, hub, input events and device configuration |
| Sound | Stereo output, tones, PSG-style synthesis, music and sample playback |
| Network | Pico 2 W Wi-Fi, DHCP, DNS, TCP/UDP, NTP, HTTP client, TLS where practical, local file transfer and terminal |
| Utilities | File manager, editor, calculator, hex viewer, search, diagnostics, configuration and clock |
| Creative | Paint, sprite/tile editor, music tracker, image and text viewers |
| Games | Nim, Snake, Pong, Breakout, Tetris-style falling blocks, board games and adventure |
| Languages | BASIC, Forth, 65C02 assembler, C cross-toolchain, small scripting language; assess further languages against memory limits |
| Distribution | Offline package media, optional repository, versioned releases, checksums, backups, developer documentation |

These are development targets, not claims of existing functionality.
Applications should run without a Mac connected. Network access is opt-in.
Do not assume a modern graphical web browser can fit the 65C02; use
RIA-assisted protocol clients and a text-oriented interface first.

## Current SDK milestone

The assembly example builds against the native console ABI. The GPK1
host tool packs, checks, stages and catalogs applications. The model
executes the package payload and observes a clean return. The native shell
now loads raw applications of up to 4096 bytes from the FAT root in model
tests. The host export command prepares verified 8.3 binaries. Physical
loader qualification, on-device package installation and repositories remain
pending.
See [SDK](../sdk/README.md).

## Engineering order

1. Keep physically qualified firmware available and maintain native tests.
2. Complete USB storage and native filesystem services; implement the
   application loader, return convention and package installation.
3. Add graphics and input event services, sound and application libraries.
4. Build native applications and language runtimes on these interfaces.
5. Bring up Wi-Fi and networking independently of the local shell: the
   bounded, authenticated diagnostic protocol is host-tested and the Wi-Fi
   link compiles; hardware association and a live paired session are next.
6. Qualify the integrated system on actual hardware, with failure and
   recovery tests. Release only verified features.

Do not substitute stubs or stock-SDK applications for native features.
