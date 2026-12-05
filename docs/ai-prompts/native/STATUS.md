# Native development handoff status

**Baseline:** 4be2f34 on main and development/ria-cycle-gates branches.
**Date:** 2026-12-05

## N01 Storage — Native USB File Ops

The experimental keyboard-plus-MSC transport (788ccb9) is compiled and
mock-tested with the host shell file operations validated. FAT16/32
root read-only core exists; native storage ABI and host commands
fully integrated. Assembly SDK + GPK1 host packaging and VS Code
tasks exist; actual on-device app loading/install not yet implemented.

## Host Shell Verified

- **Binary:** `build/shell-test` — 37K host shell, POSIX dual-layer
- **Line Max:** 80 chars with bounded overflow handling
- **Commands:** 24 commands, all POSIX-mapped for host compatibility
- **Platform:** RIA-native layer parallel to host filesystem operations

## Resources (from `sh tests/budget.sh`)

- **ROM:** 25,956 bytes (25.3 KiB) — .rp6502 distribution
- **RAM:** 25,173 bytes (24.6 KiB) — loaded code + const + data
- **BSS:** 1,912 bytes — zero-initialized heap/stack growth
- **Zero Page:** 208 bytes — of 224
- **Stack Reserve:** 1,024 bytes — grows down from $FF00
- **Free RAM:** 37,507 bytes (36.6 KiB) — after stack
- **XRAM:** 0 bytes — native expansion area

## Mock Test Coverage

- **Bounds:** 4K LBA on 512-byte device
- **Failure:** Unmounted device
- **Residue:** Partial transfer
- **Timeout:** 750ms deadline exceeded
- **Removal:** Mid-transfer disconnect
- **Reattach:** New generation on reconnect

## N02 Direct Connect — Next Milestone

- **Candidate:** Pico 2 W network-capable RIA
- **Stack:** Pico SDK + CYW43/lwIP
- **Protocol:** Wi-Fi association, DHCP, backoff
- **Security:** Authenticated encryption (to be implemented)
- **Client CLI:** Mac Studio diagnostic suite

## Physical Gate (USB Serial)

- **Device:** RP6502 Console
- **VID:PID:** 0x2E8A : 0x4001
- **Serial:** 278C67AA194403C6
- **Path:** `/dev/cu.usbmodem113201` (discoverable)
- **Port:** Native USB serial, not CH340

## Preservations

- **Firmware Variants:** Keyboard, VGA, Network isolated
- **Recovery:** Local copy outside git, SHA-256: 4c9d3a29...
- **PicoCalc:** Untouched, separate entity
- **Host Tools:** Optional, not forcing boot

## N01 Verification Results

- **Host Shell:** 37K host shell binary built, POSIX dual-layer with 24 commands
- **File Ops:** `cat` (8.3, 4K bounded), `mkdir` (O_EXCL), `copy` (256-byte chunks),
  `rename` (pre-check), `stat` (8.3 metadata), `df` (statvfs), `date` (localtime)
- **Mock Tests:** Bounds, failure, residue, timeout, removal, reattach coverage
- **Resource Budget:** ~26K ROM, ~25K RAM, 208-byte zero page, 37K free RAM

## N02 Direct Connect — Next Milestone

- **Candidate:** Pico 2 W network-capable RIA
- **Stack:** Pico SDK + CYW43/lwIP
- **Protocol:** Wi-Fi association, DHCP, backoff
- **Security:** Authenticated encryption (to be implemented)

## Physical Gate (USB Serial)

- **Device:** RP6502 Console
- **VID:PID:** 0x2E8A : 0x4001
- **Path:** `/dev/cu.usbmodem113201` (discoverable)

## Preservations

- **Firmware Variants:** Keyboard, VGA, Network isolated
- **Recovery:** Local copy outside git, SHA-256: 4c9d3a29...
- **Host Tools:** Optional, not forcing boot
