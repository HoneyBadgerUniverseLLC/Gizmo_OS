# TLS client trial

The optional `GIZMO_NET_TLS=ON` RIA build adds Mbed TLS 3.6.6 from the local Pico SDK to the existing network mailbox. No TLS code is enabled in the normal build. TLS 1.2 client only, ECDHE and AES-GCM, required certificate chain verification, hostname verification and certificate date checks. No plaintext fallback. Five selected public CA roots are generated from a local trusted CA bundle, checked against recorded SHA-256 fingerprints. No private keys or CA bundle are committed. The owner sets a current UTC Unix timestamp from a trusted clock; it advances from the monotonic timer and expires after 24 hours. No unauthenticated NTP. This is a limited-root trial, not a comprehensive trust store.

## Build

Generate the trust anchors using `python3 tools/generate_tls_roots.py /etc/ssl/cert.pem build/tls-roots/gizmo_tls_roots.h`. Use the existing netclient1 RIA configuration with `-DGIZMO_NET_TLS=ON -DGIZMO_TLS_ROOT_HEADER=/absolute/path/to/gizmo_tls_roots.h` and a separate build directory. The TLS build reserves a 160 KiB allocator and a 16 KiB main stack in non-overlapping SRAM regions. The current linker map places the heap limit at 0x2007b000 and stack at 0x2007c000-0x20080000. Firmware identity: gizmo_ria_tls2 (supersedes tls1). Keep the netclient1 recovery image.

Build `sh sdk/build-app.sh apps/native/httpsget.s httpsget 0.1.0`. Stage with `python3 tools/stage_extended_apps.py`. Join Wi-Fi using NETCTL; press i to inspect association/DHCP progress until Wi-Fi up; exit NETCTL; run /NET/HTTPSGET.BIN. Enter a current ten-digit UTC Unix timestamp (on the Mac, `date +%s`), then a DNS hostname. The app connects on port 443, waits for TLS verification, requests /, renders up to 8192 bytes of response text, then closes. Status 0x16 means clock required; 0x17 TLS failure. Consult NETCTL status for TLS error and verification flags. No persistent clock, passwords, cookies, redirects, general URL parser or full HTTP framing yet.

## Wi-Fi join diagnostics

The tls2 candidate allows 60 seconds per association/DHCP attempt and one retry after a 2-second cooldown for transient link failures or timeout. Authentication rejection, radio initialization failure and driver rejection are terminal; leave cancels the join. NETCTL i displays link status, driver return code, attempt number and elapsed time. Join credentials are retained temporarily in RIA RAM only for this explicitly requested join, wiped on success, final failure or leave; SDK internal copies are not covered by this guarantee. No automatic reconnect after a successful join.

## Tests and limitations

`sh tests/tls_stream.sh` compiles the actual TLS stream and the same Mbed TLS configuration against local loopback servers using disposable CA and leaf certificates. Verified encrypted request/response and authenticated EOF. Missing clock, wrong hostname, unknown CA, and expired leaf were rejected. Host TCP and entropy replace lwIP and RP2350 entropy; those hardware paths, timing, stack high-water and memory pressure have not been qualified. The 65C02 model verified the HTTPS app and failure paths; existing bus/storage/network tests passed. The tls1 hardware trial showed intermittent Wi-Fi join failures, also observed with netclient1; TLS negotiation was not reached. The tls2 join policy unit tests, bus model and host TLS tests passed; the new build still needs physical Wi-Fi and TLS qualification. No claim of working HTTPS on Gizmo until the owner performs a physical trial.

## Next steps

Qualify TLS hardware before introducing a bounded HTTP parser and text renderer. SSH requires a separate maintained client library, verified host keys, key management and resource measurement; TLS alone does not provide SSH. For GizmoOS/Pico/OS interoperability, qualify a common authenticated framing/file-transfer protocol without exposing an unauthenticated remote shell or enabling remote flash. No SSH or interoperability server is implemented by this change.
