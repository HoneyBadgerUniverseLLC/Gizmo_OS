# N01 — native USB storage

Inspect firmware/common/fat_ro.*, current USB MSC transport and mocks,
firmware/ria/main.c, ria_core, kernel/src, XRAM protocol and CPU model.
The experimental transport is compiled and mock-tested, not physically
qualified. Connect it to a new versioned native RIA service and BRK API
without breaking ABI 1.0 or console/keyboard behavior. Choose and document
registers, status codes, bounded request/response layout, buffer ownership,
timeouts and media-generation invalidation. Keep CPU bus service and USB
polling responsive; never perform an unbounded blocking transfer inside a
bus callback. Expose real mount/status, pwd, ls, cat and stat where supported;
report missing/unsupported media, read errors, no mount and stale handles.
Use root-only 8.3 semantics until subdirectories and long names are verified.
Escape control characters from file contents and bound reads. Read-only
first; no physical media access or writes. Test fragmented files, empty
volumes/files, malformed BPB/chains, cycles, out-of-range requests, no media,
removal mid-read, reconnect, USB hub and keyboard coexistence, timeouts and
stale completion. Add C host tests and actual 65C02 shell transcript tests.
Build existing variants and separate keyboard+MSC RIA variant; verify hashes,
size and metadata. Define owner test with a disposable synthetic USB drive
and keyboard/hub. Do not flash. Later add directory traversal, LFN, bounded
handles, seek, safe writable FAT operations, eject, recovery and copy/rename
only after read-only hardware qualification, with fault-injection tests.
