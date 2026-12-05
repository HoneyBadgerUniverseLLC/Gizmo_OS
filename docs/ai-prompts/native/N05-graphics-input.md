# N05 — graphics, mouse and gamepad

Inspect VGA scanout, framebuffer, IPC, PIX bus and hardware documents.
Keep physically verified text mode and UART fallback. Design versioned
display capabilities, bounded command protocol and backpressure. Measure
RAM, scanout/DMA timing, bandwidth and latency. Implement color text,
palette, bitmap modes appropriate to board, pixels/lines/rectangles,
font drawing, clipping, sprites/tiles and double buffering where feasible.
Prefer hardware-assisted transfers without starving bus or USB. Test
malformed/out-of-bounds drawing, mode transitions, sync/raster, scrolling,
large transfers and error recovery. Build a reusable graphics SDK and
keyboard-first Contemporary Classic menu/window/dialog toolkit with
mouse focus, selection, consistent controls, usable low-resolution layouts.
Extend TinyUSB HID enumeration to boot mouse and descriptor-driven
supported gamepads; avoid slot collisions with keyboard/hub, handle
report IDs, signed motion, buttons, axes/dead zones, hotplug, disconnect,
queue overflow and event routing. Do not claim every gamepad compatible.
Model input fixtures and physical acceptance steps. Keep text-only
applications functional and isolate new VGA firmware until approved.
