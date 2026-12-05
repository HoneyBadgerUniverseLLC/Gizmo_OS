# N03 — native kernel, loader and SDK

Read kernel/link.ld, shell workspace, BRK ABI, sdk/app.ld and GPK1 tools.
Maintain backwards compatibility for existing console calls. Define a
versioned service registry, error convention, input polling/timers and
resource ownership. Preserve resident kernel and vectors. Specify app slot,
entry/exit, zero page, stack, XRAM, arguments, ABI version, file handles,
cleanup and return-to-shell. No hardware memory protection; trusted
programs only. Validate image lengths, address ranges and overflow before
copy; reject malformed/incompatible images without running them. Test
loading an actual SDK payload from synthetic media, return to prompt,
success/error status, corrupted image, oversized app and interrupted
reads. No claim of process isolation or preemptive multitasking unless
implemented and verified. Consider cooperative scheduling after loader.

Build a real LLVM-MOS C runtime alongside assembly: startup, data/BSS,
stack policy, C-callable syscall wrappers, linker, headers, libraries,
examples, build scripts, reusable app template and API documentation.
Keep code on W65C02; delegate I/O to RIA/VGA. Verify size budgets and
reproducibility, ABI conformance, real applications in CPU model. Do not
use stock RP6502 ABI for native apps. Add debugger/monitor tooling limited
to safe host/model diagnostics. Preserve the existing VS Code workspace.
