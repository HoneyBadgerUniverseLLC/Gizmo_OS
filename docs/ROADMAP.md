# Development roadmap

GizmoOS targets a standalone RP6502 system with its own native 65C02 kernel and peripheral firmware. The reference SDK userland is not the release target.

| Milestone | State |
| --- | --- |
| Native kernel, reset and console ABI | Physical boot, SRAM readback and console pass |
| RIA bus timing | Diagnostic paced bus works; production speed unqualified |
| Independent VGA renderer and console transport | Physical display and paired console output confirmed |
| Native command shell | Nine physical USB console tests passed |
| Local USB keyboard | Physical input owner-confirmed; detailed standalone regression pending |
| Storage | Pending; start with read-only access and synthetic fixtures |
| Native application loader and versioned services | In development |
| Native file tools, editor and BASIC | Pending |
| Audio and networking | Pending |
| Optional Pico/OS interoperability | Pending |
| Recovery and release qualification | Stock and known-good firmware preserved; full qualification pending |

## Next steps

1. Record standalone cold boot, shell commands, editing, keyboard reconnect and sustained operation.
2. Implement read-only storage detection and access behind a native service interface; test missing media and I/O failures before enabling writes.
3. Define the native application memory layout, loader and return-to-shell behavior.
4. Qualify production bus timing separately from the diagnostic paced bus.

See [PROGRESS.md](../PROGRESS.md) for the physical test history. Host tests do not establish hardware qualification. Preserve known-good firmware and obtain approval before each new physical flash.
