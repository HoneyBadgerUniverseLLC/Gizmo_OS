# Gizmo OS — Native applications and SDK

## Mandatory engineering contract
Read AGENTS.md, README.md, architecture, roadmap and existing source. Preserve unrelated changes. Follow HB standards, Contemporary Classic and native LLVM-MOS C. Consult SDK headers and official RP6502 documentation; never invent APIs or registers. Keep stock RIA/VGA firmware intact. No telemetry or mandatory network, AI or companion applications. Bound buffers and measure actual target RAM, stack and code size; distinguish packaged ROM size from RAM footprint. Run host tests, native build and isolated emulator tests. Add regression tests and update docs. Report actual results, limitations and changed files. Stop after this phase. No deployment, flashing, publication, tagging or pushing without explicit approval.

## Task
Investigate documented executable and launcher semantics before choosing application model. Provide sample C and assembly applications, API documentation, build recipes and safe return-to-shell behavior. Do not invent multitasking or dynamic loading. Acceptance: emulator execution of sample applications and documented compatibility.
