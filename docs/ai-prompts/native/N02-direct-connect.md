# N02 — Gizmo direct connection and network foundation

High priority: let the authorized Mac Studio communicate with Gizmo while
its keyboard and VGA remain operational. RIA is Pico 2 W; inspect pinned
Pico SDK, CYW43/lwIP support, firmware resource/timing and existing host
tooling. Avoid importing stock runtime. Use a separate network-capable
candidate. Networking off by default; explicit local enable/disable and
provisioning. Credentials must remain out of source, logs and package files.
Implement Wi-Fi association, reconnect/backoff, IP status and DHCP; keep
offline boot working and avoid starving paced 65C02 bus/USB input.

Use SSH only if maintainable and feasible on measured resources, otherwise
an established secure transport or narrowly scoped authenticated protocol
using reviewed cryptographic libraries, with authenticated encryption,
fresh nonces/replay protection, session timeout, bounded input/output,
rate limits, revocation and explicit pairing. No plaintext credential
transport, default passwords, public listener, port forwarding, cloud
relay or arbitrary memory/command execution. Restrict diagnostics to an
allowlisted command set; do not enable remote flash/reset or writes.
Provide an explicit Mac CLI client, documented address/port, authentication
and disconnect behavior. No network probing outside the authorized target.
Verify host/model protocol tests for invalid input, wrong credentials,
replay, disconnect, timeouts, backpressure, keyboard coexistence and
resource usage. Document actual hardware setup; live access requires
owner approval and verified device identity. First target: remotely run
safe version/help/status diagnostics and capture results. Direct connection
is not proven until an actual authorized connection succeeds.

Then extend native network ABI with DNS, TCP/UDP, NTP and HTTP(S) client
where practical, bounded buffers, certificate validation, explicit outbound
requests and failure handling. Add opt-in HB Link and authenticated package
transfer only after storage/loader/security gates; no automatic install.
Text-oriented internet tools are realistic first targets; evaluate richer
clients against hardware, never promise a full modern web browser.
