# Direct connection (diagnostics)

The first network milestone lets the maintainer's Mac run safe diagnostics
on Gizmo while the local keyboard, display and storage keep working. It is
not a remote shell, not SSH, and not a general file transfer. Networking is
off by default; it requires an explicit build and local credentials.

## What exists

| Part | State |
| --- | --- |
| Bounded diagnostic protocol, server side | Host-tested, including fault injection |
| SHA-256 and HMAC-SHA256 | Host-tested against published vectors |
| Mac client (`tools/gizmo_diag.py`) | Tested against the real protocol code on loopback |
| Wi-Fi association and TCP listener (`firmware/ria/net_link.c`) | **Compiles only; never run on hardware** |

No physical device has joined a network or accepted a connection. Nothing
here qualifies Wi-Fi timing, coexistence with the USB host or storage, or
sustained operation.

## Protocol (v1)

Every frame is authenticated; there is no plaintext or unauthenticated
command path.

```
+0  magic "GZ"     +2  version = 1      +3  type
+4  payload len    +8  sequence         +10 reserved = 0
+12 payload (0..96)
    then 32-byte HMAC-SHA256 over bytes 0..payload end
```

| Type | Direction | Payload |
| --- | --- | --- |
| `HELLO` (1) | client | 16-byte client nonce |
| `CHALLENGE` (2) | server | 16-byte server nonce, 4-byte session id |
| `AUTH` (3) | client | HMAC(session key, `"auth"` ‖ both nonces) |
| `AUTH_OK` (4) | server | version, minor, max payload |
| `COMMAND` (5) | client | allowlisted name, 1–23 printable characters |
| `RESULT` (6) | server | 0, then text |
| `ERROR` (9) | server | status code, then reason |
| `BYE`/`BYE_OK` (7/8) | both | empty |

Keys:

```
session_key = HMAC-SHA256(pairing_key, "GizmoOS-diag-v1 session" ‖ client_nonce ‖ server_nonce)
auth_tag    = HMAC-SHA256(session_key, "auth" ‖ client_nonce ‖ server_nonce)
```

`HELLO`, `CHALLENGE` and `AUTH` frames are tagged with the pairing key, so
a client that does not hold the key cannot even start a session, and the
client can verify that the device holds the key. `AUTH_OK` and everything
after it is tagged with the session key. Both nonces are fresh per session,
so a recorded handshake cannot be replayed: the server answers a replayed
`HELLO` with a new nonce and the recorded `AUTH` tag no longer matches.

### Status codes

| Code | Meaning |
| --- | --- |
| 0 | OK |
| 1 | bad frame |
| 2 | authentication failed |
| 3 | bad state |
| 4 | not an allowed diagnostic |
| 5 | rate limited |
| 6 | session expired |
| 7 | replay refused |

### Limits (fixed, not configurable)

- Payload 96 bytes, frame 140 bytes, command name under 24 characters.
- Handshake must finish within 5 s; an idle session closes after 120 s.
- Commands are at least 20 ms apart; a session is closed after 128 commands.
- Two simultaneous connections; a third is aborted immediately.
- No allocation anywhere in the protocol path.

## Allowlist

The device answers only these names, and only with fixed text built from
its own state:

| Command | Response |
| --- | --- |
| `version` | kernel and protocol version |
| `help` | the allowlist itself |
| `status` | uptime and Wi-Fi link state |
| `mount` | storage presence, read-only |

There is deliberately no command that writes storage, flashes, resets,
reads arbitrary memory, opens a file by path or runs a program. Adding one
is a protocol change that needs review.

## Credentials and provisioning

Nothing about the network is in the repository.

1. Copy `firmware/ria/net_credentials.example.h` to
   `firmware/ria/net_credentials.h`. It is git-ignored. Fill in your local
   SSID, passphrase, WPA2/WPA3-PSK auth mode and a freshly generated
   32-byte key.
2. Put the same 32 raw bytes in a file only you can read, for example
   `~/.gizmo/diag.key` with mode `0600`. The client reads it with
   `--key-file`; the key never appears on a command line or in a log.
3. Generate a key with
   `python3 -c "import secrets;print(secrets.token_bytes(32))"` and transfer
   the bytes by a method you trust. Do not reuse a key across machines or
   paste it into a chat, an issue or a commit.
4. Revocation is replacing the key on both sides and rebuilding. There is no
   key server, no cloud relay and no port forwarding; the device listens
   locally and accepts only paired clients.

Open and WEP networks are not supported. The device never stores a
passphrase it was not built with; credentials live in the firmware image,
so treat any image built with real credentials as sensitive.

## Tests

```sh
sh tests/net_diag.sh     # crypto vectors, protocol faults, client on loopback
```

`tests/net_diag_test.c` drives the server through a complete handshake and
then checks: wrong key, frame-key confusion after handshake, replayed HELLO
nonce, replayed `AUTH`, replayed sequence, bad magic, oversized declared
length, junk, one-byte-at-a-time delivery, coalesced frames, handshake and
idle expiry, the command gap, the session budget, empty/spaced/long command
names and client-injected response types.

`tools/gizmo_diag.py --selftest` builds `tests/net_diag_loopback.c` — the
real `net_diag.c` behind a `127.0.0.1` socket on an ephemeral port — and
runs the real client against it, including the wrong-key, unknown-command,
replay, oversized-frame, plain-HTTP and recovery cases. Everything stays on
loopback; no external host is contacted.

## Building the candidate

```sh
# Standard builds only (no credentials present):
sh firmware/build.sh

# With a local credentials header present, build.sh additionally produces
# build/firmware-rp2350-ria-storage-net/gizmo_ria.uf2
```

The network variant is the keyboard plus storage build with
`-DGIZMO_NET_DIAG=ON`. It links the Pico SDK CYW43 and lwIP poll stack.
Without `firmware/ria/net_credentials.h` the option is refused with an
explanatory error, and the other variants build exactly as before.

A build configured with placeholder credentials is a compile check, not a
candidate: it cannot join a real network and must not be flashed.

## Physical acceptance (owner approval required)

Not yet performed. Required before any claim of a working direct connection:

1. Owner authorization for a physical trial, and the identity gate: exactly
   one `2E8A:4001` device with serial `278C67AA194403C6`.
2. Build the net variant with the owner's own credentials, record the
   SHA-256, and keep the known-good keyboard-only image for recovery. The
   gated helper (`tools/flash_candidate.py`) performs the same checks for
   this candidate as for storage; it writes nothing without an explicit
   `--authorize <sha256>` matching the file.
3. Boot with keyboard and storage attached. Confirm the shell and a `ls`
   still work, and that the monitor console stays responsive while Wi-Fi
   associates.
4. On the Mac, run `tools/gizmo_diag.py --host <device-ip> --key-file ...`
   and capture `version`, `status` and `mount`. Confirm an unpaired key is
   refused and that a second, unauthorized client gets nowhere.
5. Verify the device IP comes from the local DHCP server, that no port is
   forwarded, and that the machine still boots and runs offline with the
   access point powered off.
6. Recovery: power off, BOOTSEL, reflash the known-good image if anything
   fails.

Only an authorized live session that succeeds qualifies this milestone.
