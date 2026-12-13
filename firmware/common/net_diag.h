/* GizmoOS diagnostic protocol v1: bounded, authenticated, read-only session.
 *
 * Scope: the first direct-connection target is running safe diagnostics from
 * the maintainer's Mac. This is not SSH and not a general remote shell. It
 * cannot execute arbitrary commands, read arbitrary memory, flash, reset or
 * write storage. Every response is a fixed, allowlisted diagnostic string.
 *
 * Framing (little endian):
 *   +0  magic "GZ"        +2  version 1        +3  type
 *   +4  payload length    +8  sequence         +10 reserved (0)
 *   +12 payload (0..96)    then 32-byte HMAC-SHA256 tag over +0..payload end
 *
 * Every frame is authenticated. HELLO/CHALLENGE use the pairing key, which
 * also lets the client verify it is talking to a device that holds the key.
 * After AUTH the session key derived from both nonces tags all frames.
 *
 * Handshake:
 *   client HELLO    payload = 16-byte client nonce, sequence start
 *   server CHALLENGE payload = 16-byte server nonce + 4-byte session id
 *   client AUTH     payload = HMAC(session_key, "auth" || both nonces)
 *   server AUTH_OK  payload = protocol major, minor, max payload (u16)
 *
 * Result codes are documented in docs/DIRECT-CONNECT.md. Sessions expire,
 * sequences must strictly increase, nonces cannot be reused and commands are
 * rate limited; all limits are fixed constants, not configuration.
 */
#ifndef GIZMO_NET_DIAG_H
#define GIZMO_NET_DIAG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NET_DIAG_VERSION 1u
#define NET_DIAG_PORT 45173u
#define NET_DIAG_MAX_PAYLOAD 96u
#define NET_DIAG_TAG_SIZE 32u
#define NET_DIAG_HEADER_SIZE 12u
#define NET_DIAG_MAX_FRAME (NET_DIAG_HEADER_SIZE + NET_DIAG_MAX_PAYLOAD + NET_DIAG_TAG_SIZE)
#define NET_DIAG_NONCE_SIZE 16u
#define NET_DIAG_NAME_MAX 24u
#define NET_DIAG_RX_BUFFER (NET_DIAG_MAX_FRAME * 2u)
#define NET_DIAG_NONCE_HISTORY 8u

/* Time and rate limits, milliseconds. */
#define NET_DIAG_HANDSHAKE_MS 5000u
#define NET_DIAG_IDLE_MS 120000u
#define NET_DIAG_COMMAND_GAP_MS 20u
#define NET_DIAG_MAX_COMMANDS 128u

typedef enum {
    NET_DIAG_HELLO = 1,
    NET_DIAG_CHALLENGE = 2,
    NET_DIAG_AUTH = 3,
    NET_DIAG_AUTH_OK = 4,
    NET_DIAG_COMMAND = 5,
    NET_DIAG_RESULT = 6,
    NET_DIAG_BYE = 7,
    NET_DIAG_BYE_OK = 8,
    NET_DIAG_ERROR = 9
} net_diag_type_t;

typedef enum {
    NET_DIAG_OK = 0,
    NET_DIAG_BAD_FRAME = 1,
    NET_DIAG_BAD_AUTH = 2,
    NET_DIAG_BAD_STATE = 3,
    NET_DIAG_NOT_ALLOWED = 4,
    NET_DIAG_RATE_LIMITED = 5,
    NET_DIAG_EXPIRED = 6,
    NET_DIAG_REPLAY = 7
} net_diag_status_t;

typedef enum {
    NET_DIAG_ST_IDLE,
    NET_DIAG_ST_CHALLENGE,
    NET_DIAG_ST_OPEN,
    NET_DIAG_ST_CLOSED
} net_diag_state_t;

typedef size_t (*net_diag_send_fn)(void *ctx, const uint8_t *data, size_t len);

/* Answer one allowlisted command. Returns false for a name that is not on
 * the list. `out` is bounded and must not be trusted beyond *out_len. */
typedef bool (*net_diag_command_fn)(void *ctx, const char *name,
                                    char *out, size_t cap, size_t *out_len);

typedef struct {
    const uint8_t *key;
    size_t key_len;
    net_diag_send_fn send;
    void *send_ctx;
    net_diag_command_fn command;
    void *command_ctx;

    bool extended_commands; /* Opt-in for the management service only. */
    net_diag_state_t state;
    uint8_t session_key[NET_DIAG_TAG_SIZE];
    uint8_t client_nonce[NET_DIAG_NONCE_SIZE];
    uint8_t server_nonce[NET_DIAG_NONCE_SIZE];
    uint32_t session_id;
    uint32_t last_seq;
    uint32_t handshake_start;
    uint32_t last_rx;
    uint32_t last_command_ms;
    unsigned commands;

    uint8_t seen[NET_DIAG_NONCE_HISTORY][NET_DIAG_NONCE_SIZE];
    unsigned seen_count;
    unsigned seen_head;

    uint8_t in[NET_DIAG_RX_BUFFER];
    size_t in_len;

    net_diag_status_t close_reason;
} net_diag_t;

/* Reset the session. The key must stay valid for the session's lifetime. */
void net_diag_init(net_diag_t *diag, const uint8_t *key, size_t key_len,
                   net_diag_send_fn send, void *send_ctx,
                   net_diag_command_fn command, void *command_ctx);

/* Feed received bytes with a caller-supplied monotonic clock. Responses go
 * through `send`. Never blocks and never allocates. */
void net_diag_feed(net_diag_t *diag, const uint8_t *data, size_t len,
                   uint32_t now_ms);

/* True while a session is usable; call periodically with the same clock so
 * idle and handshake expiry also close a session that sends nothing. */
void net_diag_tick(net_diag_t *diag, uint32_t now_ms);

#endif /* GIZMO_NET_DIAG_H */
