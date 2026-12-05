# Reference SDK applications

This describes the historical stock-firmware userland. For independent native applications see [GizmoOS SDK](../sdk/README.md).

Gizmo OS applications are ordinary RP6502 ROMs. There is no multitasking or
dynamic loading: the RP6502's documented executable and launcher semantics
are used as they are.

## Executable format
A `.rp6502` ROM begins with a four-byte header — the 16-bit load address
(`0x0200`) and the 16-bit entry address — followed by the RAM image. The
LLVM-MOS RP6502 linker script emits this layout, and `rp6502_executable`
packages it. The load address is fixed at `0x0200`; programs share the same
64 KiB address space and are replaced, not loaded alongside each other.

## Startup and argv
The crt0 provides `_start`, which initializes the stack, zero page and BSS,
then calls `main`. The RIA passes argv through its argument buffer; a
program launched by the launcher receives `argv[0]` as its own path.
The crt0 fills `main(int argc, char *argv[])` only when the application
provides storage by overriding `__argv_mem(size_t size)`; with the default
NULL implementation, `argc` stays 0. See [hello.c](../apps/hello.c) for the
override.

## Launching and return-to-shell
The shell's `run <path>` command calls `ria_execl(path, NULL)`, which queues
the program load through `RIA_OP_EXEC` and only returns on failure. On
success the shell exits, and the RIA starts the queued program. When a
program exits, the RIA relaunches the launcher if one was configured (the
`LOAD` command's launcher option); otherwise control returns to the picker.
Launching Gizmo OS itself as the launcher therefore gives safe
return-to-shell behavior, documented in docs/HARDWARE-TESTING.md.

## Building an application
Add an executable target and package it:

    add_executable(my_app apps/my_app.c)
    target_include_directories(my_app PRIVATE include)
    rp6502_executable(my_app DATA default RESET default)

Assembly applications work the same way; the crt0's `_start` calls `main`,
so a `.s` file only implements `main`. See [hello.c](../apps/hello.c) and
[hello_asm.s](../apps/hello_asm.s).

## API
Applications use the documented RP6502 C API: `<rp6502.h>` for the RIA
(file, directory, attribute and XREG services) and `<stdio.h>` /
`<unistd.h>` for the portable POSIX surface. No Gizmo-specific API exists
yet; applications target the RP6502 SDK directly, which is the stable
contract.

## Caveats
- `ria_execv(path, NULL)` dereferences NULL when collecting argv; use
  `ria_execl(path, NULL)` to exec with no arguments.
- `run` replaces the running shell; return-to-shell requires the launcher
  configuration described above.
