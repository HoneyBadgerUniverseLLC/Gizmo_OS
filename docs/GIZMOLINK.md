# GizmoLink (link1)

A development-only LAN link for the native W65C02 OS. The RIA uses its
existing Wi-Fi association and persistent profile; there is no second
radio initialization. The Mac can upload a trusted raw native application
into an 8 KiB volatile staging area, verify the SHA-256, and request
execution when the shell is at its prompt. The native loader copies the
image to the application slot. Up to 1024 bytes of console output are
captured, and the return to the shell is reported separately. Local
keyboard activity interrupts the remote test and clears captured output.
Nothing is written to USB media or firmware flash by this interface.

## Mac client

From the source checkout:

```sh
python3 tools/gizmo_manage.py --host 192.168.1.210 status
python3 tools/gizmo_manage.py --host 192.168.1.210 run build/sdk/hello.bin --expect "Hello from a native GizmoOS application!"
```

Use the current DHCP address if it changes. The client reads the 32-byte
pairing key from ~/.gizmo/management.key (mode 0600), not from its command
line. All frames are HMAC-authenticated. Fresh challenges come from the
RP2350 SDK random source; host tests use the operating system random
source. Frame contents are not encrypted. Use only a trusted local LAN,
never forward the management port, never send credentials or sensitive
applications, and keep the paired UF2 private: it contains the key.
The listener rejects clients outside its local IPv4 subnet. Leaving Wi-Fi
disables the listener. One authenticated client at a time.

## Build

Use the ordinary RIA media profile (keyboard, read-only storage, PIO1,
coprocessor return, Wi-Fi client, TLS, persistent profiles and audio).
Enable GIZMO_NET_MGMT and pass GIZMO_MGMT_KEY_HEADER pointing to a private
local header defining GIZMO_MGMT_KEY as 32 comma-separated byte literals
in braces. Do not commit that header or the paired image. Build the
kernel and regenerate firmware/ria/kernel_image.c first. The link1
profile must not be built with the old standalone GIZMO_NET_DIAG profile.
The firmware name is gizmo_ria_link1.

## Qualification

The C staging service and the native kernel are exercised together in
tests/busmodel/management_test.py. Protocol and loopback tests include
authentication, replay, framing and rate limits. The Pico build compiles
with the media profile and management enabled. The device still needs
a physical BOOTSEL installation and a live paired status/upload/run test.
The link is not a general shell, interactive terminal, persistent package
installer or OTA updater. Native applications are trusted machine code,
not sandboxed; if a test hangs, use the local reset/recovery procedure.
Firmware updates still require BOOTSEL. No automatic flash or reboot.

### Physical result — December 5, 2026

Owner booted link1; Mac authenticated and successfully staged, verified,
ran and collected output from the native 61-byte HELLO.BIN. The device
returned to its shell. Client pacing was increased to 250 ms after a
response because shorter gaps occasionally triggered rate limiting.
Larger uploads, interactive programs and extended stability remain
unqualified. BOOTSEL is still required for firmware changes.

## link2 development candidate

Adds a bounded authenticated remote shell line (up to 40 printable
ASCII characters), detached execution, incremental console collection,
and single-key input while a command is running. Local keyboard
interrupts remote tracking; queued remote bytes are discarded on local
takeover and prompt completion. A trusted application is still not
sandboxed, and this is not a general terminal emulator. Output is
limited to 1024 bytes; no OTA or persistent installation.

    python3 tools/gizmo_manage.py --host DEVICE shell "help utils"
    python3 tools/gizmo_manage.py --host DEVICE shell "nim" --detach
    python3 tools/gizmo_manage.py --host DEVICE collect
    python3 tools/gizmo_manage.py --host DEVICE key 71

The native shell gained uname, mem, head, wc, bounded hex dump and
aliases dir, cls, type, rm and mv. Storage remains read-only on the
media profile. The host CPU/storage model tests pass; link2 has
compiled but has not been flashed or tested on physical hardware.
The existing link1 firmware remains installed and is the known-good
recovery image.

### link2 physical qualification — December 5, 2026

RIA serial D98BF77CCCA0054D: verified the installed link1 against
the preserved recovery image, flashed link2, independently verified
the programmed image, and confirmed the new program metadata.
VGA firmware was untouched. After owner power cycle, Wi-Fi
reassociated and authenticated status reported link2, shell ready,
122880000 sectors, read-only storage.

Remote help utils, uname -a, mem, wc /APPS/HELLO.BIN (1 8 61),
and od /APPS/HELLO.BIN passed. Root ls executed but exceeded the
1024-byte output capture; the host correctly reported truncation.
Detached Nim launch, live prompt collection, remote key 71 (q),
and return to shell passed. The final authenticated status at
65 seconds uptime reported shell ready and done 103 complete.
No storage writes. Extended stability and long-output streaming
remain unqualified.
