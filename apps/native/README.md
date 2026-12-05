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

## TesseraGrid (experimental)

TESSERA.BIN runs an 8x8 Conway Life grid on the native 65C02 with fixed dead boundaries and double-buffered generations. WASD moves the cursor (linear wrap), Space toggles, N steps, C clears, G loads a glider, Esc exits. + marks a dead cursor and @ a live cursor. Build with the native app SDK; run TESSERA.BIN from the FAT root. Host-model glider and shell return tested; physical display, acceleration, storage and HB Link exchange remain pending.
