# Native shell utilities

The link2 development kernel adds compact, streaming utilities to the
65C02 shell. Use help utils to list them.

- uname [-a]: system identification.
- mem: static CPU memory layout (not free memory).
- dir, cls, type PATH: aliases for ls, clear and cat.
- head PATH: first ten lines, escaping control bytes.
- wc PATH: line, word and byte counts using 32-bit counters.
- od PATH, hexdump PATH: first 256 bytes as hex.
- rm NAME, mv OLD NEW: aliases for del and ren; write-enabled storage
  builds only. Reject extra arguments.

These are intentionally small utilities, not POSIX-compatible programs.
They stream from the storage mailbox instead of loading a whole file
into the application slot. Path validation remains in the FAT service.
The host storage model covers empty files, multi-chunk and fragmented
files, control bytes, missing files, directories, path validation,
read-only refusal and count boundaries. Physical tests await link2.
