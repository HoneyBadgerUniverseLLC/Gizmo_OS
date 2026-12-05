# Native GizmoOS SDK (development)

This SDK targets the independent kernel, not the stock RP6502 SDK ABI.
It uses LLVM-MOS as a cross-assembler and linker.

## Build a package

Set LLVM_MOS_SDK to the installed LLVM-MOS SDK directory if it differs
from the local default.

    sh sdk/build-app.sh sdk/examples/hello.s hello 0.1.0
    python3 tools/gizmo_pkg.py inspect build/sdk/hello.gpk
    python3 tools/gizmo_pkg.py stage build/sdk/hello.gpk build/packages
    python3 tools/gizmo_pkg.py list build/packages

The VS Code workspace includes tasks for native kernel and firmware
builds, tests, package creation and local staging. Open GizmoOS in VS Code
and use Terminal > Run Task.

## ABI and memory contract (provisional)

The application entry is fixed at $2000; the expanded loader accepts 1–57088 bytes
($2000-$FEFF). The linker and host package tool enforce the same limit.
Earlier firmware still enforces the original 4096-byte limit.
The kernel owns zero page $00-$1F, the stack page and $0200-$1FFF.
CPU SRAM $F000-$FEFF is available to applications; the storage mailboxes
are in a separate XRAM address space. Application code must
preserve stack balance, use explicit workspace, and return with RTS
and a status byte in A. Do not alter vectors or kernel memory. There
is no hardware memory protection. See the native kernel ABI document.

The assembler include provides BRK call numbers and a macro that
inserts the signature byte. The linker rejects images outside the
slot and implicit data/BSS until startup support is added.

GPK1 consists of magic GPK1, a little-endian 16-bit JSON manifest length,
a canonical ASCII JSON manifest (name, version, ABI major, load address,
SHA-256), and raw machine code. The checksum detects accidental
corruption, not authenticity or trust. Only run trusted applications.

The native shell loads raw machine code, not the GPK1 container. Export a
verified package to a local staging directory before manually copying it to
a FAT volume:

    mkdir -p build/app-export
    python3 tools/gizmo_pkg.py export-raw build/sdk/hello.gpk build/app-export HELLO.BIN

On loader-enabled firmware, enter `run HELLO.BIN`. Export refuses existing
files and non-8.3 names. It performs no automatic device discovery or writes.
Only run trusted programs; the loader provides no isolation. Hardware
qualification of this loader is still pending.

The host package manager is a staging tool; on-device installation,
dependency resolution, upgrade transactions, signing, C runtime and
physical execution remain future work. Long host package names may need
a short-name mapping on the initial root-only FAT reader.

    sh tests/busmodel.sh
    sh sdk/build-example.sh
    python3 tests/busmodel/sdk_test.py
    python3 tests/pkg_test.py

## Starter applications

Build with `sh sdk/build-native-apps.sh`. Run `sh tests/busmodel.sh` to
exercise the packages through the native storage loader. The catalog, hex
converter, Nim game and console scratchpad use only the version 1 console
ABI. Escape exits interactive programs; Notes is temporary, not a file
editor. The catalog lists the separately exported 8.3 filenames.

### Optional file creation service

See [kernel ABI](../kernel/README.md) for call 4 and its 215-byte request.
PEDIT demonstrates it. Use Ctrl-S and choose a new numbered filename;
never infer a successful save from a nonzero status. Physical write
qualification is pending and must use a disposable test drive.
