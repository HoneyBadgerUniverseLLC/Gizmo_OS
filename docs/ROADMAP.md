# Development roadmap

GizmoOS targets a standalone RP6502 system with its own native 65C02 kernel and peripheral firmware. The reference userland is not the release target.

| Milestone | State |
| --- | --- |
| Native kernel, reset and console ABI | Host bus model passes |
| RIA memory loader and bus timing | Diagnostic physical boot, full SRAM readback and console echo pass |
| Independent VGA renderer and interprocessor transport | Host components; hardware output pending |
| Kernel memory map, application loader and versioned services | In development |
| Port shell, file tools, editor and BASIC to native services | Pending |
| Storage, keyboard, audio and networking | Pending |
| Optional Pico/OS interoperability | Pending |
| Recovery, installation and physical qualification | Pending |

No physical boot claim is made until the native kernel banner and console round trip have been observed on the verified RP6502. The diagnostic boot gate passed on physical hardware. Independent VGA output and production bus timing remain open. Native USB shell passed nine physical console tests. Independent VGA is the next hardware milestone. Maintain a recoverable stock image and keep hardware testing separate from model tests.

Independent VGA diagnostic raster and paired UART console firmware now
build and pass host regressions. Physical scanout and UART qualification
remain pending; preserve stock VGA recovery before replacing it.

Owner confirmed readable independent VGA waiting screen on physical
hardware. Next gate: paired RIA console forwarding to the monitor, with
USB command input.

Paired independent RIA-to-VGA console output passed physical testing, with owner visual confirmation. Next: local keyboard input and standalone interaction, then storage.

Separate standalone RIA USB keyboard host firmware builds and passes host
keyboard/FIFO tests. Physical keyboard enumeration and input, cold boot
without a Mac, and storage remain open.

Owner confirmed physical USB keyboard operation with the standalone RIA firmware. Detailed standalone regression and storage support are next.
