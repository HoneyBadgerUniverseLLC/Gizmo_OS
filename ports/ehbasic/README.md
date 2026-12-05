# Native EhBASIC port (experimental)

Derived from EhBASIC

Lee Davison's Enhanced BASIC 2.22p5, RP6502 changes from
https://github.com/picocomputer/ehbasic at
`703b053786158da4c2a79b653bf5f7d86f81724e`. The interpreter is a separately
licensed third-party work, not relicensed under the GizmoOS repository
license. Keep upstream source and compiled derivative local until
redistribution terms and notices have been reviewed.

The build uses a local pinned upstream checkout and cc65 2.19 tools. It
patches the program memory base, supplies a standalone monitor adapter,
and links an executable at $2000. The interpreter does not use the stock
RP6502 firmware. No disk LOAD or SAVE is implemented; both report an
error. Escape returns to GizmoOS by restoring the saved zero page and
stack. PEEK/POKE and machine-code access are inherently unprotected.

| CPU address range | Purpose |
| --- | --- |
| $0000–$01FF | interpreter zero page and stack, saved on entry |
| $0200–$1FFF | preserved GizmoOS kernel and workspace |
| $2000–$487C | current interpreter and monitor image |
| $487D–$4FFF | link headroom |
| $5000–$FBFF | BASIC program, variables and strings |
| $FC10–$FC60 | input buffer including terminator |
| $FC80 | saved stack pointer |
| $FD00–$FDFF | saved zero page |
| $FE00–$FEFF | saved hardware stack |

Cold start reports 44031 bytes free. The upstream FRE(0) result is a
signed 16-bit value, so large positive free-space counts can print as
negative. The optimized build occupies 10376 bytes. The default startup uses the
fixed memory ceiling because the native RIA boot verifies all CPU SRAM.
Set EHBASIC_FULL_SCAN=1 for the original diagnostic scan. The instruction
model measured 1,734,942 cycles before and 15,843 after, from entry
to Ready; USB loading time is excluded. Physical timing remains untested.

Build locally: `sh ports/ehbasic/build.sh`. Set EHBASIC_SRC and CC65_BIN
to override the default local source and tools directories.

Optional full instruction-model test (py65 1.2.0 in a local venv):

    python3 -m venv build/ehbasic/venv
    build/ehbasic/venv/bin/python -m pip install py65==1.2.0
    sh kernel/build.sh
    build/ehbasic/venv/bin/python tests/busmodel/ehbasic_test.py

Physical execution requires the expanded loader. Neither this port nor
the expanded firmware has yet been hardware-qualified.
