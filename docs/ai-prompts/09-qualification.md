# Gizmo OS — Hardware qualification and release readiness

## Mandatory engineering contract
Read AGENTS.md, README.md, architecture, roadmap and existing source. Preserve unrelated changes. Follow HB standards, Contemporary Classic and native LLVM-MOS C. Consult SDK headers and official RP6502 documentation; never invent APIs or registers. Keep stock RIA/VGA firmware intact. No telemetry or mandatory network, AI or companion applications. Bound buffers and measure actual target RAM, stack and code size; distinguish packaged ROM size from RAM footprint. Run host tests, native build and isolated emulator tests. Add regression tests and update docs. Report actual results, limitations and changed files. Stop after this phase. No deployment, flashing, publication, tagging or pushing without explicit approval.

## Task
Review all changes, repeat clean builds, test emulator and document exact physical validation steps for approved execution only. Audit memory, licenses, dependencies, documentation and failure modes. Prepare candidate notes, no release or publication. Acceptance: evidence-backed checklist with unresolved items clearly marked.
