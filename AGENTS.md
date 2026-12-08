# Repository instructions

## Active native development handoff (supersedes historical reference build guidance)

Read [native kickoff](docs/ai-prompts/00-NATIVE-KICKOFF.md) and the staged
prompts under docs/ai-prompts/native/. Current target is standalone W65C02
kernel plus independent RIA/VGA firmware. The stock SDK build and legacy
prompts below are reference-only, not native qualification. The verified
keyboard-only candidate must remain recoverable. The VS Code agent owns
implementation; the scheduled readiness monitor is read-only.

Native checks (inspect current scripts and environment first):

    sh tests/native_host.sh
    sh tests/net_diag.sh
    sh tests/busmodel.sh
    python3 tests/pkg_test.py
    sh sdk/build-example.sh
    python3 tests/busmodel/sdk_test.py
    sh firmware/build.sh

No automatic physical execution, flashing, device reset, media access,
configuration changes, live connections, tags or releases. Use exact
identity and fresh maintainer approval for hardware. USB IDs in historical
notes describe older firmware; validate the actual firmware/device against
the trusted recovery image and documented identity, not an assumed port.
Do not access the separate PicoCalc. Preserve existing changes and use
non-force synchronization only. No network access by default; remote
diagnostics must be explicit, authenticated, restricted to local network
and tested. No credentials in source, logs or test fixtures.

- Keep data local by default. Make network and AI integrations explicit and opt-in.
- Document data locations and export formats. Preserve compatibility with existing user data and test upgrades when storage changes.
- Keep secrets and personal data out of version control and test fixtures. Use synthetic examples.
- Keep changes scoped to one feature or fix. Update documentation with behavior changes and run the project checks before handing off.
- Record platform support only after verification. Leave release tagging and publishing to the maintainer unless explicitly requested.

## Build and test

The stack is CMake 3.28+, Python 3, and the LLVM-MOS SDK (RP6502 target).
Configure and build with:

    cmake --preset llvm-mos/Release -DCMAKE_PREFIX_PATH="$HOME/.local/opt/llvm-mos-v23.4.0"
    cmake --build --preset llvm-mos/Release

Then run the checks in order:

    sh tests/smoke.sh          # host regression test of the C core
    sh tests/emulator.sh       # native shell smoke test in the emulator
    ctest --test-dir build/llvm-mos/release --output-on-failure   # emulator regression
    sh tests/budget.sh         # resource budget report and check
    python3 tests/hw_test.py   # hardware identity safeguard unit tests
    python3 tests/link_test.py # transport adapter unit tests

The native build runs the resource budget check as a POST_BUILD step and
fails when the ROM or RAM footprint exceeds the documented baseline.

## Gizmo OS engineering rules
- Build for native 65C02 with documented RP6502 interfaces; maintain independent architecture.
- Use bounded buffers and measured memory budgets; distinguish emulator and hardware evidence.
- Keep stock peripheral firmware intact. Require exact hardware identity and explicit approval before device execution or persistent changes.
- Never commit private device identifiers, local paths, personal data or secrets.
- Keep host tools optional and document storage formats.
- Do not claim build or test support until source and reproducible commands are available.

## Gizmo OS-specific standards
- Use native C and LLVM-MOS; prefer portable C99 for host-testable core.
- Keep buffers bounded; check I/O results and 65C02 memory usage.
- Use documented RP6502 APIs; never flash firmware or deploy to hardware without explicit approval.
- Run `sh tests/smoke.sh`, `cmake --preset llvm-mos/Release`, and `cmake --build --preset llvm-mos/Release`.
- Record emulator and physical hardware verification separately.
- Preserve stock RIA/VGA compatibility and optional HB integrations.

## HBSS security engineering

Follow [HBSS.md](HBSS.md) and the linked portfolio standard. Apply controls proportionately, record evidence and preserve existing stronger requirements.

## Physical development hardware
The maintainer's physical Picocomputer RP6502, nicknamed Gizmo, is normally powered on and attached to this Mac via native USB serial. It was verified responding at the `]` console prompt on `/dev/cu.usbmodem113201` (RP6502 Console, USB VID:PID 2E8A:4001). Rediscover the device before connecting; device paths can change. A separate PicoCalc may also be attached: never confuse the two. Use the official RP6502 host tools and inspect their supported commands before use. Coordinate exclusive serial access, and do not interrupt an active program. Physical execution of Gizmo OS requires maintainer approval; never flash either Pico, overwrite storage, or change persistent configuration without separate explicit authorization. Prefer emulator qualification first and record physical test results separately.

### Mandatory device identity gate
Before opening any physical serial port, enumerate USB serial devices (for example with pyserial list_ports). Require exactly one match for USB VID 0x2E8A, PID 0x4001, and serial number 278C67AA194403C6 (Gizmo's RP6502 Console). Use only that matched device path explicitly in host tooling; never rely on automatic port selection, first available port, or a cached path. If identity is missing, ambiguous, or different, STOP and ask the maintainer. Never connect to the CH340 USB Serial adapter (VID:PID 1A86:7523, currently /dev/cu.usbserial-11220) from this project. Do not probe other ports. This gate applies to all hardware scripts, tests, and manual instructions.

Follow the [HB style standard](https://github.com/HoneyBadgerUniverseLLC/.github/blob/main/STYLE-STANDARD.md): straightforward code, concise READMEs, and complete documentation where needed.
