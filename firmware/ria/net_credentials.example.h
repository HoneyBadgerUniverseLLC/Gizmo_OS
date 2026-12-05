/* Template for the local, git-ignored credentials header.
 *
 * Copy to firmware/ria/net_credentials.h, fill in your own network and a
 * freshly generated 32-byte pairing key, and keep the file out of version
 * control (it is git-ignored). Never commit real credentials, and never
 * reuse a key from an example or a log.
 *
 * Generate a key:
 *   python3 -c "import secrets;print(secrets.token_bytes(32))"
 * then write the 32 bytes as a C initializer, or load the same bytes into
 * the key file the Mac client reads (~/.gizmo/diag.key, mode 0600).
 */
#ifndef GIZMO_NET_CREDENTIALS_H
#define GIZMO_NET_CREDENTIALS_H

#define GIZMO_WIFI_SSID "your-local-ssid"
#define GIZMO_WIFI_PASSWORD "your-local-passphrase"
/* WPA2/WPA3-PSK. Open and WEP networks are intentionally unsupported. */
#define GIZMO_WIFI_AUTH CYW43_AUTH_WPA2_AES_PSK

/* 32 bytes, unique per device, matching the client's key file. */
#define GIZMO_DIAG_KEY { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, \
                         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, \
                         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, \
                         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }

#endif /* GIZMO_NET_CREDENTIALS_H */
