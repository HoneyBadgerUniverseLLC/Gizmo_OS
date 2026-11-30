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

## Physical development hardware
The maintainer's physical Picocomputer RP6502, nicknamed Gizmo, is normally powered on and attached to this Mac via native USB serial. It was verified responding at the `]` console prompt on `/dev/cu.usbmodem113201` (RP6502 Console, USB VID:PID 2E8A:4001). Rediscover the device before connecting; device paths can change. A separate PicoCalc may also be attached: never confuse the two. Use the official RP6502 host tools and inspect their supported commands before use. Coordinate exclusive serial access, and do not interrupt an active program. Physical execution of Gizmo OS requires maintainer approval; never flash either Pico, overwrite storage, or change persistent configuration without separate explicit authorization. Prefer emulator qualification first and record physical test results separately.

### Mandatory device identity gate
Before opening any physical serial port, enumerate USB serial devices (for example with pyserial list_ports). Require exactly one match for USB VID 0x2E8A, PID 0x4001, and serial number 278C67AA194403C6 (Gizmo's RP6502 Console). Use only that matched device path explicitly in host tooling; never rely on automatic port selection, first available port, or a cached path. If identity is missing, ambiguous, or different, STOP and ask the maintainer. Never connect to the CH340 USB Serial adapter (VID:PID 1A86:7523, currently /dev/cu.usbserial-11220) from this project. Do not probe other ports. This gate applies to all hardware scripts, tests, and manual instructions.
