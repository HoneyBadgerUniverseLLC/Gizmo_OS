# Gizmo/OS Technical Guide

A technical entry point for builders of the independent RP6502 operating
environment. Read the [user guide](USER_GUIDE.md) for the practical
experience. Stock RP6502 SDK builds in src/ and apps/ are historical
reference userland; they do not qualify independent native firmware.

## Architecture and ownership

The W65C02 executes an independent assembly kernel. The RP2350 RIA
supplies console, XRAM windows, reset/vector and storage services;
the paired RP2350 VGA processor owns video generation. The exact
physical board and firmware role must be verified before touching
hardware. Earlier bring-up uses software-paced PHI2; a PIO bus layer
and higher-speed operation have their own qualification boundaries.
The [hardware reference](HARDWARE.md) records the manifold and pin maps.
[Architecture](ARCHITECTURE.md) and [coprocessor protocol](COPROCESSOR.md)
describe subsystem boundaries and framed messages.

## Native boot and memory contract

Kernel assembly is in kernel/src/ with linker script kernel/link.ld.
The independent RIA loader copies the RAM image, reads it back through
a second CPU loop, and holds reset if the verification fails; vectors
are installed only after verification. The kernel reset entry is $0200;
the register window $FFE0-$FFFF supplies the vectors and service
registers, not ordinary SRAM. The console ABI uses $FFE0 ready flags,
$FFE1 TX and $FFE2 RX. Kernel space occupies low memory; initial
zero-page ownership includes $00-$1F plus page-one stack. Native app
entry is $2000 and the expanded profile accepts up to 57088 bytes
through $FEFF. Earlier builds have smaller bounds. CPU SRAM and the
RIA's separate XRAM are not interchangeable.

The BRK syscall convention uses a signature byte, call number in A,
arguments in X/Y and result in A (X:A for 16-bit). Calls 1, 2, 3 provide
version, putchar, getchar; optional call 4 requests creation of a new
short-name file via a 215-byte structure, maximum 200 data bytes.
Unknown calls return FF. The [kernel ABI](../kernel/README.md) is
authoritative for register preservation and memory maps.

## Storage and application packages

Storage control at $FFE3 starts one command; bit 7 means busy.
XRAM request $F000 and response $F100 hold bounded messages. RIA owns
FAT16/FAT32 reads, not the CPU. Medium-generation checks prevent a
read crossing insertion/removal; root 8.3 entries and streamed escaped
file content are intentionally limited. Writes are a distinct experiment.
Read [storage ABI](STORAGE.md), [XRAM](XRAM.md) and [persistence](PERSISTENCE.md).

GPK1 packages contain a canonical manifest, ABI/load address and SHA-256
plus raw code. The digest detects corruption, not author trust.
The staging/export tool creates an 8.3 raw executable for the native
shell loader. There is no address-space isolation. Compile only trusted
code, keep kernel/stack ownership intact, return RTS with a status in A,
and obey the version-specific slot bound. The [SDK](../sdk/README.md)
has assembly examples, package inspection and non-overwriting export.

## Builds, models and hardware gates

Use LLVM-MOS for the 65C02 kernel and Arm GNU toolchain plus the Pico SDK
for the RIA/VGA images. From the root, the native instructions include:

    sh tests/native_host.sh
    sh tests/busmodel.sh
    python3 tests/pkg_test.py
    sh sdk/build-example.sh
    python3 tests/busmodel/sdk_test.py
    sh firmware/build.sh

See [native firmware](../firmware/README.md) and repository AGENTS.md for
toolchain setup, current board editions, artifact paths and identity gates.
Build/model passes exercise logic and instruction semantics, not electrical
timing. Follow [qualification](QUALIFICATION.md) and [progress](../PROGRESS.md)
for physical evidence. No automatic flash, reset, storage write or live
connection; require exact device and role, matched recovery images and
explicit authorization. Keep stock and experimental paired transport
separate. Verify both sides are safe before enabling coprocessor UART.

## Interfaces and extension points

- [Native utilities](SYSTEM-UTILITIES.md) — streaming shell commands.
- [Network client](NETWORK-CLIENT.md), [TLS client](TLS-CLIENT.md)
  and [GizmoLink](GIZMOLINK.md) — diagnostics and approved transport.
- [Multimedia](MULTIMEDIA.md) and [HB Link integration](HB-LINK-APPS.md).
- [Native ecosystem roadmap](NATIVE-ECOSYSTEM-ROADMAP.md), [provenance](PROVENANCE.md)
  and [release process](RELEASING.md).

For a regression, record exact RIA/VGA artifacts and kernel revision,
model transcript, capability and failure status. Separate model tests,
bench measurements and physical interactive results. Preserve the
known recovery pair and avoid treating historical stock-userland tests
as native release evidence.
