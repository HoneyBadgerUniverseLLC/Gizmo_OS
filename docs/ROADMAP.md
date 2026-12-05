# Development roadmap

GizmoOS targets a standalone RP6502 system with its own native 65C02 kernel and peripheral firmware. The reference userland is not the release target.

| Milestone | State |
| --- | --- |
| Native kernel, reset and console ABI | Host bus model passes |
| RIA memory loader and bus timing | Paced clock and CPU readback model pass; physical boot pending |
| Independent VGA renderer and interprocessor transport | Host components; hardware output pending |
| Kernel memory map, application loader and versioned services | In development |
| Port shell, file tools, editor and BASIC to native services | Pending |
| Storage, keyboard, audio and networking | Pending |
| Optional Pico/OS interoperability | Pending |
| Recovery, installation and physical qualification | Pending |

No physical boot claim is made until the native kernel banner and console round trip have been observed on the verified RP6502. The next gate is physical RIA bus service and SRAM readback, followed by VGA output. Maintain a recoverable stock image and keep hardware testing separate from model tests.
