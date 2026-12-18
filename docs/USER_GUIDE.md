# Gizmo/OS User Guide

Gizmo/OS is an independent experimental environment for the RP6502
Picocomputer. It lets a hobbyist explore native 65C02 computing with
a keyboard, VGA display, command prompt and small applications. It is
a development preview, not a finished drop-in replacement for stock
firmware. A known keyboard-only candidate has been exercised on physical
hardware; storage, later apps and variants have separate qualification.

## Before you begin

You need the RP6502 Picocomputer, the correct paired RIA/VGA hardware,
a VGA monitor and a wired keyboard for standalone input. The supported
experimental pair is RP2350-based; the RIA may be Pico 2 W or the
separate unqualified offline Pico 2 variant. Preserve the original
firmware and the matched recovery pair. Do not flash a random UF2,
mix stock and independent firmware, or plug a running RIA USB host
port into another USB host. This repository does not offer a qualified
public installer. Start with the [firmware guide](../firmware/README.md)
and [hardware qualification](QUALIFICATION.md). If you only want to
explore, the instruction-level host bus model needs no physical board.

## First session on an already prepared machine

When the native kernel is running look for the banner and the
`gizmo>` prompt. Type commands and press Enter. Try:

    help
    version
    sysinfo
    echo Hello Gizmo
    calc 0A+05

The calculator performs 8-bit hexadecimal arithmetic (0A + 05 = 0F),
not decimal spreadsheet calculations. `ascii` displays character
information; `nim` is a small game. Enter submits a line, Backspace
erases and Ctrl+C cancels input; not all terminal escape sequences or
history are supported. Keep lines short (63 characters in the documented
native shell). `help utils` lists extended development utilities if
supported by your exact firmware.

## Read files without risking existing data

Storage support is a separately tested candidate. Use a spare FAT16/FAT32
USB medium, with a root-level plain ASCII file called HELLO.TXT prepared
on another computer. When using a storage-enabled matched build:

    mount
    ls
    stat HELLO.TXT
    cat HELLO.TXT

Native storage is normally read-only; it accepts short 8.3 filenames.
There is no general write-capable file editor in the qualified baseline.
Do not use an important drive to test experimental writes. If the
command reports unsupported, that build lacks the service. See
[storage](STORAGE.md) for variant details.

## Apps and practical experiments

The native SDK includes sample applications, a scratchpad, converter,
Nim and additional development programs. Use the [SDK guide](../sdk/README.md)
to build and export a trusted raw program such as HELLO.BIN to a local
staging directory. On a loader-enabled candidate, place it on the
disposable FAT medium and try `run HELLO.BIN`. Escape exits the interactive
starter apps; notes in the scratchpad are temporary. The loader and
SD/USB save functions have not been qualified in every physical build.
Check [development progress](../PROGRESS.md) and `help` before trying
BASIC, networking or TesseraGrid commands; available commands vary.
Native programs share memory and have no isolation.

A useful experiment is to prepare text on a computer and read it on a
65C02, explore hexadecimal arithmetic, then assemble your own tiny
console application. For day-to-day use, rely only on functions verified
on your particular firmware pair, not the roadmap.

## Troubleshooting and recovery

| Problem | Next step |
| --- | --- |
| No VGA display or prompt | Verify the exact firmware pair and monitor; use the documented recovery workflow rather than changing wiring blindly. |
| Keyboard or serial input missing | Identify whether RIA is in host-keyboard or USB serial device mode. They cannot both use the same controller at once. Power down before reconnecting. |
| Mount fails | Check a spare short-name FAT16/FAT32 root medium and supported firmware; don't format your existing card. |
| App unavailable | Check version/help, native SDK and candidate status. Stock SDK apps are a different environment. |
| Network missing | Offline Pico 2 RIA has no Wi-Fi; network features require matching Pico 2 W firmware and their own qualification. |

Save diagnostic output, exact candidate identity and symptoms. Do not
include credentials or unique device identifiers in public issues.

## More information

- [Technical guide](TECHNICAL_GUIDE.md) — hardware, native boot and ABI.
- [Native kernel](../kernel/README.md) and [SDK](../sdk/README.md).
- [Firmware/recovery](../firmware/README.md), [storage](STORAGE.md)
  and [qualification](QUALIFICATION.md).
- [Historical stock SDK apps](APPLICATIONS.md) — not the native ABI.
