# Qualification checklist

## Native standalone firmware

Physical qualification has advanced beyond the historical reference-userland results below. See [PROGRESS.md](../PROGRESS.md) for exact commits and evidence: full SRAM readback, native shell, independent VGA, paired console, and owner-confirmed keyboard input. Detailed cold-boot, keyboard reconnect, sustained standalone operation, storage and production bus timing remain open. Run `sh tests/native_host.sh` for portable native component regressions and `sh tests/busmodel.sh` with LLVM-MOS installed for native kernel model tests.

## Historical reference-userland qualification

Phase 09 evidence for Gizmo OS 0.1.0-dev. Each item is marked with its
actual result; unresolved items are listed explicitly. No physical
execution, release or publication has been performed.

## Clean build

From a deleted build tree:

```sh
cmake --preset llvm-mos/Release -DCMAKE_PREFIX_PATH="$HOME/.local/opt/llvm-mos-v23.4.0"
cmake --build --preset llvm-mos/Release
```

Result: clean configure and build of four targets — `gizmo`, `hello_c`,
`hello_asm` and the emulator — with no warnings. The build's POST_BUILD
resource budget check passes.

## Tests

| Check | Command | Result |
| --- | --- | --- |
| Host regression | `sh tests/smoke.sh` | PASS |
| Native emulator smoke | `sh tests/emulator.sh` | PASS |
| Emulator regression | `ctest --test-dir build/llvm-mos/release` | PASS 4/4 (shell, interface, apps, build) |
| Resource budget | `sh tests/budget.sh` | PASS |
| Hardware identity safeguards | `python3 tests/hw_test.py` | PASS 11/11 |
| Transport adapter | `python3 tests/link_test.py` | PASS 6/6 |

## Resources

| Resource | Baseline | Budget | Result |
| --- | --- | --- | --- |
| Packaged ROM | 25,943 B | reported only | within |
| RAM image | 25,160 B | <= 28 KiB | within |
| BSS | 1,912 B | <= 2 KiB | within |
| Zero page | 208 B | <= 224 B | within (16 B headroom) |
| Free RAM | 37,520 B | >= 32 KiB | within |
| XRAM | 0 B | reserved map | unused by design |

Sample applications: `hello_c` 5,343 B, `hello_asm` 334 B.

## Licenses

See [PROVENANCE.md](PROVENANCE.md) for the Phase 01 audit and current
licensing scope. Original Gizmo/OS code is GPL-3.0-only; independently
authored TesseraGrid application source is also available under MIT.
Existing GPLv3 grants, upstream tooling, derived PIO, assets and other
third-party terms remain in effect. This clarification does not qualify
any binary for redistribution; review the applicable dependency notices
and source obligations before release.

## Dependencies

Required: CMake 3.28+, Python 3, LLVM-MOS SDK v23.4.0 (RP6502 target).
Optional: pyserial (gizmo_link serial transport), lsof (conflict check).
No runtime network, telemetry, AI or companion application. SDK bootstrap
requires network once; downloaded tooling is retained locally.

## Failure modes and limitations

- `main(int argc, char *argv[])` receives argv only when the application
  overrides `__argv_mem`; the default crt0 leaves `argc` at 0 (documented in
  APPLICATIONS.md).
- The console's readline layer consumes arrow escape sequences, so the
  interface navigates with `j`/`k`.
- `rename` is non-atomic when it must remove an existing name; Gizmo refuses
  that case up front but the existence check is best-effort.
- `SAVE:` is not listable without a subpath in the emulator.
- `date` reflects the RIA time source and may read 1970-01-01 until the RTC
  is set.
- `run` replaces the shell; return-to-shell requires launching Gizmo OS as
  the RIA launcher (hardware `LOAD` workflow).
- The browser truncates names longer than 39 characters for display.
- RAM image and zero page headroom are narrow (763 B and 16 B respectively);
  a size-reduction pass is recommended before further features.

## Unresolved items

- Physical hardware validation: identification and conflict checks pass,
  but no build has been run on Gizmo; execution awaits maintainer approval
  per [HARDWARE-TESTING.md](HARDWARE-TESTING.md).
- Write transfers over Gizmo Link are deliberately refused.
- Release tagging, release notes and publication are left to the maintainer.
- argv, launcher return-to-shell and RTC behavior are unverified on
  hardware.

## Candidate release notes

The [CHANGELOG.md](../CHANGELOG.md) Unreleased section is the candidate
release-note source. It is not a release; versioning and tagging remain
with the maintainer.
