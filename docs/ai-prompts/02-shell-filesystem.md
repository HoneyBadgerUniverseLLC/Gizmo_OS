# Gizmo OS — Shell and read-only filesystem

## Mandatory engineering contract
Read AGENTS.md, README.md, architecture, roadmap and existing source. Preserve unrelated changes. Follow HB standards, Contemporary Classic and native LLVM-MOS C. Consult SDK headers and official RP6502 documentation; never invent APIs or registers. Keep stock RIA/VGA firmware intact. No telemetry or mandatory network, AI or companion applications. Bound buffers and measure actual target RAM, stack and code size; distinguish packaged ROM size from RAM footprint. Run host tests, native build and isolated emulator tests. Add regression tests and update docs. Report actual results, limitations and changed files. Stop after this phase. No deployment, flashing, publication, tagging or pushing without explicit approval.

## Task
Introduce a bounded parser and small command registry. Add cd, stat, bounded text viewing, df where supported and improve ls. Handle quoted paths, drive prefixes and invalid arguments. Prevent terminal escape injection from file contents. Use synthetic fixtures. Acceptance: native tests for empty directories, long paths, binary files, missing files and truncation.
