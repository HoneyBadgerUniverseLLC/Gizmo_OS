# Architecture
Gizmo OS is a native 65C02 application environment. The stock RIA and VGA firmware remain untouched. Use documented RP6502 APIs rather than inventing hardware registers. Keep the shell, platform adapters and applications separate as they grow.

## Boundaries
- Native core: bounded buffers, explicit resource budgets, no host assumptions.
- RIA adapter: file, input, sound and system services, introduced incrementally.
- VGA adapter: text first; graphics only after verified API and hardware tests.
- Host tools: optional, independent; HB Link may gain an RP6502 adapter later.
- Storage: no writes in initial shell; future formats documented and exportable.
- Interface: Contemporary Classic where appropriate; readable text and keyboard-first navigation.
