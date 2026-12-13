# HB Link applications

An optional Mac-hosted LAN room shared by Pico/OS, Gizmo/OS and the Mac.
No cloud service, account, internet dependency or persistent synchronization.
Both operating systems remain usable independently. This is a relay, not a
direct device-to-device socket connection.

Start a room from the Gizmo_OS checkout:

    python3 tools/hb_relay.py --bind YOUR_PRIVATE_IPV4 --port 8766 --seconds 600

Use the printed room URL (called BASE below). On the Mac:

    python3 tools/hb_peer.py BASE app help
    python3 tools/hb_peer.py BASE app tally
    python3 tools/hb_peer.py BASE app tally mac 0 plus

On Pico/OS, use the existing fetch command:

    fetch BASE/a/tally
    fetch BASE/a/tally/pico/1/plus

On Gizmo/OS, run HBLINK.BIN and enter the relay host, port and path, e.g.
 /h/ROOM/a/tally/gizmo/2/plus (substitute actual room).
During development, tools/hb_probe.py builds a noninteractive native
client for a single explicit request; tools/gizmo_manage.py deploys it.

## Shared applications

All mutation commands take the current revision to prevent repeated
or stale requests from applying twice. The Mac relay serializes changes.

| App | Read path (relative to BASE) | Mutation path |
| --- | --- | --- |
| Message | NODE | FROM/TO/TEXT |
| Tic-tac-toe | a/ttt/P1/P2 | a/ttt/P1/P2/ACTOR/REV/CELL |
| Three-player Nim | a/nim | a/nim/ACTOR/REV/COUNT |
| Shared Life | a/life | a/life/ACTOR/REV/toggle/XY or a/life/ACTOR/REV/step |
| Shared counter | a/tally | a/tally/ACTOR/REV/plus or minus |
| Short notes | a/note/NODE | a/note/NODE/REV/TEXT |

Node names are mac, pico and gizmo. Tic-tac-toe supports all three
two-player pairings independently; the third node may spectate. Cells
are numbered 1 through 9. Nim starts at 15 stones, rotates mac, pico,
gizmo; take 1 to 3, last stone wins. Life is an 8x8 fixed-edge Conway
board, coordinates x,y both 0..7. The relay calculates generations;
native TesseraGrid synchronization and offload remain separate work.
Notes are 1..32 URL-safe ASCII characters. Messages are short printable
ASCII; percent-encode spaces. Each room starts with fresh application state.

## Limitations and qualification

Plain HTTP is intentionally restricted to a trusted private LAN and
non-sensitive game or test data. The ephemeral room identifier is a
shared capability, not strong per-device authentication. Node labels
are self-declared. No credentials, sensitive files, firmware, commands,
or secrets belong in this protocol. The separately paired GizmoLink
management service is unchanged. Close the relay to discard room state.
The existing Pico/OS firmware uses fetch; a dedicated hblink command
is being developed independently. The generic Gizmo/OS native client
builds with the SDK, and unattended probes have been physically tested.

Host tests cover all six message directions, all three TTT pairings,
three-player Nim, Life, notes, tally, stale revisions and illegal moves.
Physical messaging passed all six directions through the Mac relay.
The shared counter passed a physical Mac/Pico/Gizmo sequence.

A physical tic-tac-toe test also passed: Pico/OS played cell 1, Gizmo/OS
played cell 5 and Mac read X../.O./... at revision 2. The physical
tests used the existing firmware on both devices, without flashing.

## HB Link Desktop

On macOS with Python 3 and Tk installed, run:

    python3 tools/hb_desktop.py --bind YOUR_PRIVATE_IPV4 --port 8766

The desktop owns a temporary relay for the lifetime of its window. Copy the
displayed room URL into the existing Pico/OS and Gizmo/OS clients.
Tabs cover messages, all tic-tac-toe pairings, three-player Nim, collaborative
Life, counter and notes, and temporary file offers. Close the window to
discard the room. No launch agent or permanent network service is installed.

File exchange is bounded to 4096 bytes per direction, with one occupied slot
per ordered pair. The sender begins a named offer, sends 24-byte hex chunks
at strict sequential offsets, and seals it. The receiver reads the manifest
and the sealed chunks, then verifies length and SHA-256. A desktop save
requires an explicit destination and refuses to overwrite any file.
For the device command clients, paths relative to the room are:

    f/begin/FROM/TO/NAME/SIZE
    f/put/FROM/TO/ID/OFFSET/HEX
    f/seal/FROM/TO/ID
    f/status/FROM/TO
    f/get/FROM/TO/ID/OFFSET
    f/discard/FROM/TO/ID

The small physical test transferred bytes 00 01 02 03 41 7F 80 FE FF
0A 0D 2A from Pico/OS via the Mac to Gizmo/OS, using the existing
firmware. The Mac matched the SHA-256 digest, and Gizmo/OS returned the
exact 12 bytes as hex text. This proves the transport, not native
binary file save or autonomous transfer on either device. The room
is not encrypted or authenticated per node. Use only non-sensitive
data on a trusted LAN and stop the room when finished.

The desktop GUI smoke test uses synthetic files, checks its actual
upload and receive methods, verifies the bytes and checks that an
existing output file is not overwritten. It does not use personal files.

## Binary download and authenticated deployment

The room supports f/raw/FROM/TO/ID for sealed binary offers. Existing
hex-chunk paths remain available. The HTTP integration test verifies
embedded NUL, high-bit and newline bytes without text conversion.

For an explicitly selected existing Gizmo/OS file of 1 to 256 bytes,
authenticated link2 can export a read-only copy:

    python3 tools/hb_gizmo_export.py --host DEVICE /APPS/HELLO.BIN NEW.bin

The exporter compares two reads, checks file size and contiguous
offsets, and refuses to overwrite a Mac destination. The physical
61-byte hello application matched the SDK original exactly.

For trusted GPK packages:

    python3 tools/hb_package_run.py --host DEVICE PACKAGE.gpk
    python3 tools/hb_package_run.py --host DEVICE --run PACKAGE.gpk

The first command only verifies the package. Explicit --run checks
manifest, ABI, size (maximum 8192 bytes), and digest before the paired
GizmoLink transport checks the uploaded payload and executes it.
This is volatile deployment, not persistent installation. GPK hashes
verify integrity, not publisher authenticity. Run only trusted code.
The hello package was physically deployed and returned to its shell.
