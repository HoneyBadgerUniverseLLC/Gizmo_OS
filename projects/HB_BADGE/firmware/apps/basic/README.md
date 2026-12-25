# HB BASIC engine source and Badge adapter
Imported verbatim from Gizmo-HBBASIC 773a1f38870224ffb5ec3b75fea627dc11b0674d:
- ports/msbasic/upstream/m6502.asm: Microsoft BASIC 6502 v1.1, MIT.
- ports/msbasic/upstream/LICENSE: original Microsoft MIT grant.
- ports/msbasic/tools/m6502_to_ca65.py: Gizmo adaptation/conversion tool, GPLv3.
- ports/msbasic/PROVENANCE.md: historical upstream audit, reproduced unchanged
  as UPSTREAM-PROVENANCE.md (its relative links refer to the original tree).

The Microsoft source and license blobs match the verified upstream pin
7460af2c03ae19c0e60ff327489229d2005b9357. Do not modify the upstream files.
No EhBASIC, original Badge firmware or unlicensed RP6502 code is included.
The Badge profile retains the Gizmo language overlays and immutable engine.
The monitor copies initialized zero page ($0020-$00FF), entry ($2000),
interpreter ($2020 onward, below $4800), and buffer ($4800-$481F) from the
32 KiB ROM to RAM. Program storage starts at $4820; RAM top is $7F00.
Startup uses the fixed memory limit and default terminal width without
asking for values. The original Microsoft copyright is retained, followed
by a line identifying the Microsoft BASIC engine as MIT-licensed. Gizmo
adaptations remain GPLv3.
The serial adapter masks high-bit output, preserves registers, and redirects
input through the real IRQ sampling routine. Ctrl-C while reading returns
to the monitor. Nonblocking Ctrl-C during program execution is not supported;
LOAD/SAVE return an unsupported message. 2/16 KiB RAM is rejected.

Run the parent verify.sh for native CPU and app integration tests. Include
the Microsoft MIT notice with every source or binary distribution.
