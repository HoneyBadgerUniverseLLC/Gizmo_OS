# Native storage

GizmoOS will access storage through the independent RIA firmware, not the
stock RP6502 operating environment.

The first component is a portable, read-only FAT reader in
`firmware/common/fat_ro.c`. It accepts a sector-read callback and the
medium's capacity. There is no write callback. It supports 512-byte
logical sectors, FAT16 and FAT32, unpartitioned volumes and primary
FAT partitions in an MBR. It lists root directory entries and reads
regular files by ASCII 8.3 name, including fragmented files.

Limitations: no kernel storage ABI or physical USB storage qualification yet; FAT12, GPT, extended partitions,
non-512-byte sectors, long filenames, subdirectory traversal, writes,
or filesystem repair. The reader bounds disk access and cluster traversal;
it is not a filesystem consistency checker. Mounting and reading do not
modify the medium.

Run `sh tests/fat_ro.sh` for synthetic disk fixtures, including FAT16 and
FAT32, partition bounds, fragmented root and file chains, malformed FAT
entries, empty files and injected read failure.

An experimental keyboard-plus-MSC build adds a TinyUSB read-only adapter
for LUN 0 on the first supported 512-byte medium. Its static transfer
buffer stays quarantined on a 750 ms timeout until completion or removal.
A media generation token prevents an old FAT mount reading a replacement
disk. The adapter is host-tested; the kernel does not call it yet.
The keyboard-only firmware remains a separate build.

Run `sh tests/storage_host.sh` for transport mocks. Build with
`sh firmware/build.sh`; the separate candidate is
`build/firmware-rp2350-ria-storage/gizmo_ria.uf2`. Do not flash for file
access testing until the native storage ABI is implemented.
Expose storage to the 65C02 through a versioned native service interface
only after transport and filesystem checks pass. No physical disk or
firmware qualification is implied by these tests.
