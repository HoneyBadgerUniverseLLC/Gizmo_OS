# HB_BADGE development
1. Verify memory, latches, reset and IRQ behavior; use cycle-timed serial line and accurate LED segment mapping, not imaginary UART registers. Read/write at ROM address space have different effects.
2. Build a native 32 KiB ROM with reset and vectors, stable ROM API, 9600 baud 8N1 serial I/O, LED refresh/scroll, RAM check and monitor. Boot actual machine code in emulator.
3. Port HB BASIC, HB PILOT and TesseraGrid to this API with authentic 65C02 code and bounded RAM use. Support terminal-based TesseraGrid, LED status, deterministic seed/step tests; test at least 32 KiB profile and graceful reduced-memory behavior.
4. Independent CPU validation, ROM size and hash, end-to-end terminal transcripts, serial timing/IRQ tests, deterministic TesseraGrid comparisons and macOS native UI with LED display, terminal, reset, ROM loading and debugger.
5. Physical assembly, clock/serial and LED verification only after device has missing parts restored. Never overwrite original EPROM.

## Application integration gates
- Expand silicon-level timing verification, invalid-BCD edge behavior, and bus-cycle accuracy; all documented W65C02S opcodes and reserved NOP encodings are implemented at instruction level.
- Confirm real line-timed ROM serial receive, not a host shortcut; establish stable console ABI for all platforms.
- HB BASIC: adapt the audited MIT Microsoft BASIC-derived HB BASIC implementation, preserving all attribution; validate arithmetic, strings, variables, control flow, editing and RAM limits.
- HB PILOT: adapt existing native port and preserve GPL/legacy grants; test T/A/M/J, subroutines and interactive input.
- TesseraGrid: adapt the MIT engine and preserve deterministic behavior; independently compare board state, population, generation and boundary cases; use serial terminal UI.
