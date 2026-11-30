# Gizmo OS — Optional HB Link interoperability

## Mandatory engineering contract
Read AGENTS.md, README.md, architecture, roadmap and existing source. Preserve unrelated changes. Follow HB standards, Contemporary Classic and native LLVM-MOS C. Consult SDK headers and official RP6502 documentation; never invent APIs or registers. Keep stock RIA/VGA firmware intact. No telemetry or mandatory network, AI or companion applications. Bound buffers and measure actual target RAM, stack and code size; distinguish packaged ROM size from RAM footprint. Run host tests, native build and isolated emulator tests. Add regression tests and update docs. Report actual results, limitations and changed files. Stop after this phase. No deployment, flashing, publication, tagging or pushing without explicit approval.

## Task
Inspect existing HB Link and official RP6502 host tooling. Design a separate opt-in transport adapter with explicit device selection, timeouts and read-only operations first. No mandatory companion apps; no automatic uploads or firmware changes. Acceptance: mocked transport and emulator tests; physical transfers require separate approval.
