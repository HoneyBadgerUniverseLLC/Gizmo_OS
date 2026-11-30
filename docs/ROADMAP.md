# Development roadmap

Each phase is independently testable and subject to revision based on engineering evidence.

1. Establish build, regression tests, memory budgets and hardware qualification safeguards.
2. Expand shell and read-only filesystem exploration.
3. Add system utilities and documented resource management.
4. Introduce safe file operations with explicit overwrite and deletion safeguards.
5. Develop an accessible keyboard-first text environment.
6. Explore native graphics and audio with documented peripheral interfaces.
7. Establish application development tools and native execution conventions.
8. Evaluate optional HB Link interoperability.
9. Complete qualification and release documentation.

No delivery dates, release guarantees or unsupported platform claims. Prioritize useful daily operation over demonstrations.

## Status

Phases 01–09 are implemented and validated by the host suite, native LLVM-MOS build and RP6502 emulator regression tests; see CHANGELOG.md and docs/QUALIFICATION.md for evidence. Physical hardware qualification is prepared but remains pending maintainer approval.
