/* GizmoOS diagnostic protocol v1. See net_diag.h. */
#include "net_diag.h"
#include "sha256.h"

#include <string.h>
#ifdef PICO_ON_DEVICE
#include <pico/rand.h>
#else
#include <stdio.h>
#endif

static bool fresh_nonce(uint8_t out[16]) {
#ifdef PICO_ON_DEVICE
    rng_128_t r; get_rand_128(&r); memcpy(out, &r, 16); return true;
#else
    FILE *f = fopen("/dev/urandom", "rb");
    if (!f) return false;
    size_t n = fread(out, 1, 16, f); fclose(f); return n == 16;
#endif
}

#define MAGIC0 'G'
#define MAGIC1 'Z'

static const char label_session[] = "GizmoOS-diag-v1 session";
static const char label_auth[] = "auth";

static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put32(uint8_t *p, uint32_t v)
{
    put16(p, (uint16_t)v);
    put16(p + 2, (uint16_t)(v >> 16));
}

static uint16_t get16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (uint16_t)p[1] << 8);
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static const uint8_t *frame_key(const net_diag_t *diag)
{
    return diag->state == NET_DIAG_ST_OPEN ? diag->session_key : diag->key;
}

static size_t frame_key_len(const net_diag_t *diag)
{
    return diag->state == NET_DIAG_ST_OPEN ? NET_DIAG_TAG_SIZE : diag->key_len;
}

/* Build one frame in `out` and send it. Returns false when the transport
 * could not take the whole frame. */
static bool emit(net_diag_t *diag, uint8_t type, uint32_t seq,
                 const uint8_t *payload, size_t len)
{
    uint8_t frame[NET_DIAG_MAX_FRAME];
    if (len > NET_DIAG_MAX_PAYLOAD)
        len = NET_DIAG_MAX_PAYLOAD;
    frame[0] = MAGIC0;
    frame[1] = MAGIC1;
    frame[2] = NET_DIAG_VERSION;
    frame[3] = type;
    put16(frame + 4, (uint16_t)len);
    put32(frame + 6, seq);
    put16(frame + 10, 0);
    if (len)
        memcpy(frame + NET_DIAG_HEADER_SIZE, payload, len);
    size_t signed_len = NET_DIAG_HEADER_SIZE + len;
    hmac_sha256(frame_key(diag), frame_key_len(diag),
                frame, signed_len, frame + signed_len);
    size_t total = signed_len + NET_DIAG_TAG_SIZE;
    return diag->send(diag->send_ctx, frame, total) == total;
}

static void emit_error(net_diag_t *diag, uint32_t seq, net_diag_status_t code,
                       const char *text)
{
    uint8_t payload[NET_DIAG_MAX_PAYLOAD];
    payload[0] = (uint8_t)code;
    size_t n = text ? strlen(text) : 0;
    if (n > sizeof payload - 1)
        n = sizeof payload - 1;
    if (n)
        memcpy(payload + 1, text, n);
    emit(diag, NET_DIAG_ERROR, seq, payload, n + 1);
}

static void close_session(net_diag_t *diag, net_diag_status_t reason)
{
    diag->state = NET_DIAG_ST_CLOSED;
    diag->close_reason = reason;
    diag->in_len = 0;
    memset(diag->session_key, 0, sizeof diag->session_key);
}

static bool nonce_seen(const net_diag_t *diag, const uint8_t *nonce)
{
    for (unsigned i = 0; i < diag->seen_count; ++i)
        if (hmac_safe_equal(diag->seen[i], nonce, NET_DIAG_NONCE_SIZE))
            return true;
    return false;
}

static void remember_nonce(net_diag_t *diag, const uint8_t *nonce)
{
    memcpy(diag->seen[diag->seen_head], nonce, NET_DIAG_NONCE_SIZE);
    diag->seen_head = (diag->seen_head + 1u) % NET_DIAG_NONCE_HISTORY;
    if (diag->seen_count < NET_DIAG_NONCE_HISTORY)
        diag->seen_count++;
}

static void derive_keys(net_diag_t *diag)
{
    hmac_sha256_t ctx;
    uint8_t session[NET_DIAG_TAG_SIZE];
    hmac_sha256_init(&ctx, diag->key, diag->key_len);
    hmac_sha256_update(&ctx, label_session, sizeof label_session - 1);
    hmac_sha256_update(&ctx, diag->client_nonce, NET_DIAG_NONCE_SIZE);
    hmac_sha256_update(&ctx, diag->server_nonce, NET_DIAG_NONCE_SIZE);
    hmac_sha256_final(&ctx, session);
    memcpy(diag->session_key, session, sizeof session);
    memset(session, 0, sizeof session);
}

static void expected_auth_tag(const net_diag_t *diag, uint8_t out[NET_DIAG_TAG_SIZE])
{
    hmac_sha256_t ctx;
    hmac_sha256_init(&ctx, diag->session_key, NET_DIAG_TAG_SIZE);
    hmac_sha256_update(&ctx, label_auth, sizeof label_auth - 1);
    hmac_sha256_update(&ctx, diag->client_nonce, NET_DIAG_NONCE_SIZE);
    hmac_sha256_update(&ctx, diag->server_nonce, NET_DIAG_NONCE_SIZE);
    hmac_sha256_final(&ctx, out);
}

static uint32_t make_session_id(const net_diag_t *diag)
{
    uint8_t tag[NET_DIAG_TAG_SIZE];
    hmac_sha256(diag->key, diag->key_len,
                diag->client_nonce, NET_DIAG_NONCE_SIZE, tag);
    uint32_t id = get32(tag);
    memset(tag, 0, sizeof tag);
    return id;
}

/* A session id must never be zero: the client treats zero as "not set". */
static uint32_t nonzero(uint32_t value)
{
    return value ? value : 1u;
}

static bool handle_hello(net_diag_t *diag, const uint8_t *payload, size_t len,
                         uint32_t seq, uint32_t now)
{
    if (len != NET_DIAG_NONCE_SIZE)
    {
        emit_error(diag, seq, NET_DIAG_BAD_FRAME, "hello nonce length");
        return false;
    }
    /* Report a repeated nonce as a replay before the more general state
     * check, so an operator can tell the two apart. */
    if (nonce_seen(diag, payload))
    {
        emit_error(diag, seq, NET_DIAG_REPLAY, "nonce reused");
        return false;
    }
    if (diag->state == NET_DIAG_ST_CHALLENGE || diag->state == NET_DIAG_ST_OPEN)
    {
        emit_error(diag, seq, NET_DIAG_BAD_STATE, "session already started");
        return false;
    }
    remember_nonce(diag, payload);
    memcpy(diag->client_nonce, payload, NET_DIAG_NONCE_SIZE);
    if (!fresh_nonce(diag->server_nonce)) {
        close_session(diag, NET_DIAG_BAD_STATE); return false;
    }
    derive_keys(diag);
    diag->session_id = nonzero(make_session_id(diag));
    diag->last_seq = seq;
    diag->handshake_start = now;
    diag->state = NET_DIAG_ST_CHALLENGE;

    uint8_t out[NET_DIAG_NONCE_SIZE + 4];
    memcpy(out, diag->server_nonce, NET_DIAG_NONCE_SIZE);
    put32(out + NET_DIAG_NONCE_SIZE, diag->session_id);
    if (!emit(diag, NET_DIAG_CHALLENGE, seq, out, sizeof out))
        close_session(diag, NET_DIAG_BAD_FRAME);
    return true;
}

static void handle_auth(net_diag_t *diag, const uint8_t *payload, size_t len,
                        uint32_t seq, uint32_t now)
{
    if (diag->state != NET_DIAG_ST_CHALLENGE)
    {
        emit_error(diag, seq, NET_DIAG_BAD_STATE, "auth without challenge");
        close_session(diag, NET_DIAG_BAD_STATE);
        return;
    }
    if (len != NET_DIAG_TAG_SIZE)
    {
        emit_error(diag, seq, NET_DIAG_BAD_FRAME, "auth length");
        close_session(diag, NET_DIAG_BAD_FRAME);
        return;
    }
    uint8_t expected[NET_DIAG_TAG_SIZE];
    expected_auth_tag(diag, expected);
    bool ok = hmac_safe_equal(expected, payload, sizeof expected);
    memset(expected, 0, sizeof expected);
    if (!ok)
    {
        /* Never say which part was wrong. */
        emit_error(diag, seq, NET_DIAG_BAD_AUTH, "authentication failed");
        close_session(diag, NET_DIAG_BAD_AUTH);
        return;
    }
    diag->last_seq = seq;
    diag->last_rx = now;
    diag->last_command_ms = now;
    diag->commands = 0;
    diag->state = NET_DIAG_ST_OPEN;

    uint8_t out[4] = {
        (uint8_t)NET_DIAG_VERSION, 0,
        (uint8_t)NET_DIAG_MAX_PAYLOAD, 0
    };
    if (!emit(diag, NET_DIAG_AUTH_OK, seq, out, sizeof out))
        close_session(diag, NET_DIAG_BAD_FRAME);
}

static void handle_command(net_diag_t *diag, const uint8_t *payload, size_t len,
                           uint32_t seq, uint32_t now)
{
    if (diag->state != NET_DIAG_ST_OPEN)
    {
        emit_error(diag, seq, NET_DIAG_BAD_STATE, "not authenticated");
        return;
    }
    if (!len || len >= (diag->extended_commands ? NET_DIAG_MAX_PAYLOAD : NET_DIAG_NAME_MAX))
    {
        emit_error(diag, seq, NET_DIAG_BAD_FRAME, "command length");
        return;
    }
    if (diag->commands >= NET_DIAG_MAX_COMMANDS)
    {
        emit_error(diag, seq, NET_DIAG_RATE_LIMITED, "command budget");
        close_session(diag, NET_DIAG_RATE_LIMITED);
        return;
    }
    if (diag->commands && now - diag->last_command_ms < NET_DIAG_COMMAND_GAP_MS)
    {
        emit_error(diag, seq, NET_DIAG_RATE_LIMITED, "too fast");
        return;
    }
    char name[NET_DIAG_MAX_PAYLOAD];
    for (size_t i = 0; i < len; ++i)
    {
        uint8_t c = payload[i];
        if (c < 0x21 || c > 0x7E)
        {
            emit_error(diag, seq, NET_DIAG_BAD_FRAME, "command characters");
            return;
        }
        name[i] = (char)c;
    }
    name[len] = 0;

    char text[NET_DIAG_MAX_PAYLOAD];
    size_t text_len = 0;
    bool known = diag->command &&
        diag->command(diag->command_ctx, name, text, sizeof text, &text_len);
    diag->commands++;
    diag->last_command_ms = now;
    if (!known)
    {
        emit_error(diag, seq, NET_DIAG_NOT_ALLOWED, "not an allowed diagnostic");
        return;
    }
    if (text_len > sizeof text - 1)
        text_len = sizeof text - 1;
    uint8_t payload_out[NET_DIAG_MAX_PAYLOAD];
    payload_out[0] = 0;
    memcpy(payload_out + 1, text, text_len);
    if (!emit(diag, NET_DIAG_RESULT, seq, payload_out, text_len + 1))
        close_session(diag, NET_DIAG_BAD_FRAME);
}

static void handle_frame(net_diag_t *diag, const uint8_t *frame, size_t total,
                         uint32_t now)
{
    if (total < NET_DIAG_HEADER_SIZE + NET_DIAG_TAG_SIZE)
        return close_session(diag, NET_DIAG_BAD_FRAME);
    uint8_t type = frame[3];
    size_t len = get16(frame + 4);
    uint32_t seq = get32(frame + 6);
    if (total != NET_DIAG_HEADER_SIZE + len + NET_DIAG_TAG_SIZE)
        return close_session(diag, NET_DIAG_BAD_FRAME);

    uint8_t tag[NET_DIAG_TAG_SIZE];
    hmac_sha256(frame_key(diag), frame_key_len(diag),
                frame, NET_DIAG_HEADER_SIZE + len, tag);
    bool good = hmac_safe_equal(tag, frame + NET_DIAG_HEADER_SIZE + len, sizeof tag);
    memset(tag, 0, sizeof tag);
    if (!good)
    {
        emit_error(diag, seq, NET_DIAG_BAD_AUTH, "frame authentication failed");
        close_session(diag, NET_DIAG_BAD_AUTH);
        return;
    }

    if (diag->state == NET_DIAG_ST_CLOSED)
        return;
    if (diag->state != NET_DIAG_ST_IDLE && seq <= diag->last_seq )
    {
        emit_error(diag, seq, NET_DIAG_REPLAY, "sequence replay");
        close_session(diag, NET_DIAG_REPLAY);
        return;
    }
    if (diag->state == NET_DIAG_ST_CHALLENGE && now - diag->handshake_start > NET_DIAG_HANDSHAKE_MS)
    {
        emit_error(diag, seq, NET_DIAG_EXPIRED, "handshake timeout");
        close_session(diag, NET_DIAG_EXPIRED);
        return;
    }
    if (diag->state == NET_DIAG_ST_OPEN && now - diag->last_rx > NET_DIAG_IDLE_MS)
    {
        emit_error(diag, seq, NET_DIAG_EXPIRED, "session idle");
        close_session(diag, NET_DIAG_EXPIRED);
        return;
    }
    if (diag->state == NET_DIAG_ST_OPEN)
        diag->last_rx = now;
    /* Every accepted frame advances the sequence, including ones the
     * handlers reject, so a refused frame cannot be replayed either. */
    diag->last_seq = seq;

    const uint8_t *payload = frame + NET_DIAG_HEADER_SIZE;
    switch (type)
    {
    case NET_DIAG_HELLO:
        handle_hello(diag, payload, len, seq, now);
        return;
    case NET_DIAG_AUTH:
        handle_auth(diag, payload, len, seq, now);
        return;
    case NET_DIAG_COMMAND:
        handle_command(diag, payload, len, seq, now);
        return;
    case NET_DIAG_BYE:
        emit(diag, NET_DIAG_BYE_OK, seq, NULL, 0);
        close_session(diag, NET_DIAG_OK);
        return;
    default:
        /* The server never accepts a response type from a client. */
        emit_error(diag, seq, NET_DIAG_BAD_STATE, "unexpected frame");
        close_session(diag, NET_DIAG_BAD_STATE);
        return;
    }
}

static void drain(net_diag_t *diag, uint32_t now)
{
    size_t offset = 0;
    while (diag->state != NET_DIAG_ST_CLOSED && diag->in_len - offset >= NET_DIAG_HEADER_SIZE)
    {
        const uint8_t *p = diag->in + offset;
        if (p[0] != MAGIC0 || p[1] != MAGIC1 || p[2] != NET_DIAG_VERSION)
        {
            close_session(diag, NET_DIAG_BAD_FRAME);
            return;
        }
        size_t len = get16(p + 4);
        if (len > NET_DIAG_MAX_PAYLOAD)
        {
            close_session(diag, NET_DIAG_BAD_FRAME);
            return;
        }
        size_t total = NET_DIAG_HEADER_SIZE + len + NET_DIAG_TAG_SIZE;
        if (diag->in_len - offset < total)
            break;
        handle_frame(diag, p, total, now);
        offset += total;
    }
    /* close_session() clears the buffer, so a closed session must not
     * compact leftovers with a stale offset. */
    if (diag->state == NET_DIAG_ST_CLOSED)
    {
        diag->in_len = 0;
        return;
    }
    if (offset)
    {
        memmove(diag->in, diag->in + offset, diag->in_len - offset);
        diag->in_len -= offset;
    }
}

void net_diag_init(net_diag_t *diag, const uint8_t *key, size_t key_len,
                   net_diag_send_fn send, void *send_ctx,
                   net_diag_command_fn command, void *command_ctx)
{
    memset(diag, 0, sizeof *diag);
    diag->key = key;
    diag->key_len = key_len;
    diag->send = send;
    diag->send_ctx = send_ctx;
    diag->command = command;
    diag->command_ctx = command_ctx;
    diag->state = NET_DIAG_ST_IDLE;
}

void net_diag_feed(net_diag_t *diag, const uint8_t *data, size_t len,
                   uint32_t now_ms)
{
    if (!data || !len || !diag->send || !diag->key || !diag->key_len)
        return;
    if (diag->state == NET_DIAG_ST_CLOSED)
        return;
    while (len)
    {
        size_t room = sizeof diag->in - diag->in_len;
        if (!room)
        {
            close_session(diag, NET_DIAG_BAD_FRAME);
            return;
        }
        size_t take = len < room ? len : room;
        memcpy(diag->in + diag->in_len, data, take);
        diag->in_len += take;
        data += take;
        len -= take;
        drain(diag, now_ms);
        if (diag->state == NET_DIAG_ST_CLOSED)
            return;
    }
    net_diag_tick(diag, now_ms);
}

void net_diag_tick(net_diag_t *diag, uint32_t now_ms)
{
    if (diag->state == NET_DIAG_ST_CHALLENGE &&
        now_ms - diag->handshake_start > NET_DIAG_HANDSHAKE_MS)
    {
        emit_error(diag, diag->last_seq, NET_DIAG_EXPIRED, "handshake timeout");
        close_session(diag, NET_DIAG_EXPIRED);
    }
    else if (diag->state == NET_DIAG_ST_OPEN &&
             now_ms - diag->last_rx > NET_DIAG_IDLE_MS)
    {
        emit_error(diag, diag->last_seq, NET_DIAG_EXPIRED, "session idle");
        close_session(diag, NET_DIAG_EXPIRED);
    }
}
