# Native storage

GizmoOS will access storage through the independent RIA firmware, not the
stock RP6502 operating environment.

The first component is a portable, read-only FAT reader in
`firmware/common/fat_ro.c`. It accepts a sector-read callback and the
medium's capacity. There is no write callback. It supports 512-byte
logical sectors, FAT16 and FAT32, unpartitioned volumes and primary
FAT partitions in an MBR. It lists root directory entries and reads
regular files by ASCII 8.3 name, including fragmented files.

Limitations: no USB transport yet, FAT12, GPT, extended partitions,
non-512-byte sectors, long filenames, subdirectory traversal, writes,
or filesystem repair. The reader bounds disk access and cluster traversal;
it is not a filesystem consistency checker. Mounting and reading do not
modify the medium.

Run `sh tests/fat_ro.sh` for synthetic disk fixtures, including FAT16 and
FAT32, partition bounds, fragmented root and file chains, malformed FAT
entries, empty files and injected read failure.

Next: a TinyUSB MSC adapter sharing the RIA USB-host controller with the
keyboard. Keep the known-good keyboard-only firmware as a separate build.
Expose storage to the 65C02 through a versioned native service interface
only after transport and filesystem checks pass. No physical disk or
firmware qualification is implied by these tests.
