# Outbound network trial 1

Separate optional RIA firmware GIZMO_NET_CLIENT=ON with PIO1, read-only
USB storage and coproc2 return support. The radio is not initialized
until explicit local join. No listeners, automatic reconnect, remote
shell, remote flash or remote file access. No embedded credentials.
Supports WPA2-PSK printable ASCII SSIDs (1-32) and passphrases (8-63),
DHCP IPv4, DNS and one outbound TCP stream. Credentials are cleared from
application scratch and mailbox and the service's local credential copy;
radio/SDK internal copies are not guaranteed erased. No disk persistence.

## NETCTL.BIN

Run from NET/NETCTL.BIN on this firmware. i status, j join (masked
password), l leave, c connect host and decimal port, s send one line
with CRLF, r read up to 128 bytes, x close. Esc/Ctrl-C exits and closes
TCP. The Wi-Fi association stays up unless l is selected. Network output
is sanitized to printable ASCII and CR/LF. Do not send credentials or
private data over raw TCP. This is a manually polled line console,
not a Telnet negotiation implementation, SSH, TLS, or web browser.

## Mailbox

Commands at FFE3, request F000, response F100, length-prefixed reply.
30 status (text); 31 join (SSID len, pass len, SSID, pass); 32 leave;
33 connect (host len, decimal port len, host, port); 34 send (len 1-128,
bytes); 35 receive; 36 close; 37 check connected. Return values 17 pending,
18 offline, 19 failed, 20 try again, 21 EOF; storage status 6 bad request.
Join and connect accepted do not mean completed. TCP send success means
queued, not remote delivery. Receive ring and advertised window 2048
bytes, consumption advances window. One outstanding connection, DNS
generation rejects stale callbacks, connection timeout 15 s and join
timeout 20 s. CLOSE aborts the TCP PCB; it is not a graceful drain.

## Qualification

Protocol field limits and credential cleanup passed native host tests.
65C02 application tests use mocked network responses and check request
bytes, masking, rendering and shell return. Actual CYW43/lwIP firmware
compiled. Physical Wi-Fi, DHCP, DNS, TCP, USB contention and VGA return
during network activity are not qualified. SDK polling and USB transfers
can stall the software-paced CPU and interrupt timely UART reception.
Do not deploy as the default image before bench testing.

Use a trusted local test server first. Then DNS and a public HTTP server
with nonsensitive requests only. For HTTPS, integrate a maintained TLS
library with time, trust roots and hostname validation; for SSH, evaluate
a maintained embedded client with verified host keys and secure entropy.
No custom cryptography. Add NTP, bounded HTTP parser, file transfer and
terminal handling only after transport qualification.
