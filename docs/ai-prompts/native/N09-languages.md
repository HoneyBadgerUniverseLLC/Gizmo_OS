# N09 — programming languages and development environment

Implement a useful native BASIC interpreter with numbered programs,
LIST/RUN, variables, expressions, control flow, input/output, bounded
execution and later file save/load and graphics/sound extensions. Add
Forth with data/return stack bounds, dictionary, interpreter/compiler,
error recovery and optional file support. Add a small native 65C02
assembler/monitor for trusted local development using explicit permitted
app workspace; avoid remote arbitrary memory/execution. Provide C cross
development via LLVM-MOS SDK; assess small native C compiler or other
language only if RAM/performance support it. Consider a small scripting
language and REPL. Design language-independent SDK services and examples.
Test syntax errors, invalid arithmetic, stack overflow, cancellation,
resource exhaustion, persistent format compatibility and application exit.
Build editor/integration and VS Code project templates, build/pack/test
tasks and API reference. No pretend language implementation or stock
firmware dependency.
