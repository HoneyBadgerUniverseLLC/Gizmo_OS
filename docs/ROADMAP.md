# Development roadmap

GizmoOS targets a standalone RP6502 system with its own native 65C02 kernel and peripheral firmware. The reference SDK userland is not the release target.

| Milestone | State |
| --- | --- |
| Native kernel, reset and console ABI | Physical boot, SRAM readback and console pass |
| RIA bus timing | Diagnostic paced bus works; production speed unqualified |
| Independent VGA renderer and console transport | Physical display and paired console output confirmed |
| Native command shell | Physical USB console and expanded standalone shell/built-ins owner-approved |
| Local USB keyboard | Physical input owner-confirmed; detailed standalone regression pending |
| Storage | Read-only FAT32 qualified on hardware; write path (transport, ABI, shell) host-tested behind a separate build, physical write trial pending |
| Native application loader and versioned services | SDK example and host package tools pass model tests; device loader pending |
| Native file tools, editor and BASIC | Pending |
| Direct connection (diagnostics) | Protocol, crypto and Mac client host-tested; Wi-Fi link compiles, never run on hardware |
| Audio | Pending |
| Optional Pico/OS interoperability | Pending |
| Recovery and release qualification | Stock and known-good firmware preserved; full qualification pending |

## Next steps

1. Standalone boot and expanded shell confirmed by owner; detailed editing, keyboard reconnect and sustained operation remain to be qualified.
2. Add safe writable FAT operations with fault injection, building on the physically qualified read-only path.
3. Qualify the Wi-Fi diagnostic link on hardware with the owner's credentials and a paired Mac client.
4. Define the native application memory layout, loader and return-to-shell behavior.
5. Qualify production bus timing separately from the diagnostic paced bus.

See [PROGRESS.md](../PROGRESS.md) for the physical test history. Host tests do not establish hardware qualification. Preserve known-good firmware and obtain approval before each new physical flash.

The full application, graphics, input, audio, network, language, SDK and management targets are in [ECOSYSTEM.md](ECOSYSTEM.md).
