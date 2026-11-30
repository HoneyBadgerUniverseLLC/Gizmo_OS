# Repository instructions

- Keep data local by default. Make network and AI integrations explicit and opt-in.
- Document data locations and export formats. Preserve compatibility with existing user data and test upgrades when storage changes.
- Keep secrets and personal data out of version control and test fixtures. Use synthetic examples.
- Keep changes scoped to one feature or fix. Update documentation with behavior changes and run the project checks before handing off.
- Record platform support only after verification. Leave release tagging and publishing to the maintainer unless explicitly requested.

## Build and test

Add the exact local build, test, and formatting commands once the project stack is selected.

## Gizmo OS-specific standards
- Use native C and LLVM-MOS; prefer portable C99 for host-testable core.
- Keep buffers bounded; check I/O results and 65C02 memory usage.
- Use documented RP6502 APIs; never flash firmware or deploy to hardware without explicit approval.
- Run `sh tests/smoke.sh`, `cmake --preset llvm-mos/Release`, and `cmake --build --preset llvm-mos/Release`.
- Record emulator and physical hardware verification separately.
- Preserve stock RIA/VGA compatibility and optional HB integrations.
