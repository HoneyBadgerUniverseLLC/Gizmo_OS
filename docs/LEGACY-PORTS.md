# Original-drive port inventory

Read-only inventory of the original PICO6502 4 GB volume (251 visible
files, 112 BAS, 90 RP6502, 17 BIN, 14 PUZZ), and the Y pre-layout backup
(50 BAS, 50 BSC, 10 GFX and one LIB). No original disk writes performed.

* Text BASIC: Creative Computing collection, including 23 Matches, Life,
  Lunar, Hammurabi, calendar, Mastermind, blackjack, chess-like puzzles.
  Files are numbered ASCII source. Native LOAD needs a bounded text
  importer; verify line length, dialect and unsupported file/graphics calls.
* Arcade: Tetris, Galaga, Raiders, Star Swarms, Frogger, Invaders,
  Asteroids, Breakout. Need native sprites, collision, input and sound
  before faithful ports. FROG.BIN is a new turn-based character game,
  not a port of Paul Robson's original.
* Graphics: Mandelbrot, Barnsley fern, affine transforms, Life, paint,
  tile/sprite/line/blitter demonstrations. Use native VGA worker and
  a separately qualified graphics protocol.
* Productivity: Gizmo editor, text adventure and puzzle assets; retain
  assets and notices, review licenses before redistribution.
* Languages: original EhBASIC, Woz monitor, inline assembler. New SDK
  ByteVM is a separate tiny stack language, not a full Forth.
* Communications: original terminal and rp6502.py, serial examples.
  Native Wi-Fi association, outbound TCP/DNS, terminal, TLS and SSH
  are distinct milestones. Do not mistake raw TCP for SSH or HTTPS.

The Y-backup BAS files examined are tokenized, not plain text; the
original Creative Computing source files are ASCII. Stock RP6502
executables use a different ABI and cannot be assumed runnable.
Prioritize clean native reimplementations and documented licensed ports.
