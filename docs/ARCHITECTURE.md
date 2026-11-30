# Architecture

Gizmo OS is an independent native 65C02 operating environment layered on the documented RP6502 platform services. It is not replacement RIA or VGA firmware, nor a port of either Mellivora project.

## Design boundaries

- Native core: small, bounded, testable C components and explicit resource budgets.
- Platform services: documented RIA interfaces for input, storage, timing and other supported operations.
- Video and audio: use documented peripheral capabilities, with explicit XRAM allocation and restoration of console state.
- Applications: establish a native execution model only after evaluating supported platform mechanisms.
- Host tooling: optional, with explicit device identity and authorization before physical operations.
- Data: local by default; document persistent formats and safe recovery before introducing writes.

Preserve upstream firmware compatibility, distinguish emulator results from physical validation, and avoid undocumented hardware assumptions. Contemporary Classic means readable text, restrained colors, visible focus and keyboard-first navigation.

This document describes intended architecture, not released functionality.
