# Native application starter set

| Binary | Purpose | Controls |
| --- | --- | --- |
| CATALOG.BIN | Application catalog | Returns automatically |
| HEX.BIN | Convert one hexadecimal digit to four binary digits | 0–9, A–F, Esc |
| NIM.BIN | Take-away game against the computer | 1–3, Esc |
| NOTES.BIN | Temporary console scratchpad, 80 characters per line | Type, Backspace, Enter, Esc |
| FORTH.BIN | Experimental 8-bit stack interpreter | 0–9, A–F, +, -, d, x, ., Esc |
| EDITOR.BIN | Full-screen RAM-only editor, 240 bytes | Type, Backspace, Enter, Esc |
| PEDIT.BIN | Create-only 200-byte note editor | Ctrl-S, choose 1–9, Esc/Ctrl-C |
| HELLO.BIN | SDK demonstration | Returns automatically |

These are trusted native 65C02 programs, not GPK containers. The loader
firmware must support `run NAME.BIN`. No filesystem writes, graphics
service or network access are required. The scratchpad does not save to
disk; Esc echoes the current line before returning.

Build with `sh sdk/build-native-apps.sh`. Use the package tool's
`export-raw` command to export each package to an empty local directory.
Copy the BIN files to the root of the identified FAT drive only with owner
approval; never overwrite an existing file without checking. No physical
qualification has been performed for this set.

The firmware application menu is available with the new `apps` command. It selects known 8.3 names and invokes the native loader. The currently installed loader can execute the new applications directly with `run FORTH.BIN` and `run EDITOR.BIN`; menu support requires the newer firmware. The stack interpreter is Forth-inspired, not a full Forth implementation.

PEDIT requires the optional file-create ABI and write-enabled firmware for
saving. It creates NOTE1.TXT through NOTE9.TXT, never replaces a file, and
does not open or update existing documents. On the read-only or older
firmware it reports save unavailable. The new shell command `pkg list`
queries the actual FAT entries of the eight known starter programs; it
is an inventory, not a package installer or dependency resolver.

## Extended collection (host-tested)

TTT.BIN two-player tic-tac-toe; FROG.BIN turn-based frog crossing;
RULE90.BIN stepped cellular automaton; PAINT.BIN 8x8 character art;
TALLY.BIN 32-entry single-digit tally (hex display); BYTEVM.BIN
80-character interpreted stack program, hex digits, + - * : ! .
All use only the existing native console ABI; no firmware change.
They do not save data. Esc or Ctrl-C returns to the shell.

NETCTL.BIN is a raw TCP line console for the optional network trial only.
See docs/NETWORK-CLIENT.md; current installed firmware does not support it.

## TesseraGrid 0.2

Native 36x22 cellular automata laboratory for GizmoOS, running directly on the 65C02 with the existing 80x30 VGA text console. Double-buffered generations, Conway B3/S23 and HighLife B36/S23, fixed or toroidal boundaries, five-digit generation (16-bit wrap) and population counters, editable cells, continuous simulation and three relative pacing settings.

| Key | Action |
| --- | --- |
| WASD | Move cursor within grid |
| Space | Toggle cell, pause |
| P | Run/pause |
| N or Enter | Single step |
| + / - | Relative speed |
| C / G / B | Clear / glider / blinker |
| L / O / R | Lightweight spaceship / pulsar / pseudorandom |
| T / H | Toggle topology / rule |
| Q / Esc / Ctrl-C | Return to shell |

Build with `sh sdk/build-app.sh apps/native/tessera.s tessera 0.2.0`. Install the verified staged binary in APPS on the identified USB volume; preserve the old version before replacing. Run `run /APPS/TESSERA.BIN`. Supports both RP2350 RIA editions; no firmware update needed. Native CPU-model tests compare generations to a Python reference, including edge/corner wrap, patterns, editing, random seeds, counters and continuous mode. The owner confirmed both the earlier 8x8 version and 0.2 worked on physical Gizmo. Color/pixel graphics, sound, persistent pattern files, pointer input and network tile exchange remain future work.

## GFXDEMO.BIN

Native graphics trial via the existing coprocessor mailbox. Requires VGA gfx1, no RIA firmware change. Draws a color-bar and geometry test at 320x240 logical resolution; any key restores text mode. Unsupported VGA firmware is detected and refused.

## NETPREF.BIN

Optional persistent Wi-Fi settings console. On persist1 RIA, v and y
explicitly authorize saving the entered WPA2 password to unencrypted
on-board flash after successful association and DHCP. u joins saved,
f and y disconnects and forgets, l disconnects for this boot, j joins
without updating the saved profile. i reports the saved status without
printing credentials. See docs/PERSISTENCE.md. Old RIA refuses profile
operations; ordinary network commands retain their meaning.

## SOUND.BIN

Optional RIA stereo audio test. Requests three simultaneous triangle-wave
voices with finite duration, stereo pan and envelopes. Any key stops the
notes. Requires the media1 RIA or Pico 2 audio1 candidate; older RIA refuses
cleanly. Connect only to the board's documented audio output. Start at
low amplifier volume. Physical audio qualification pending.
