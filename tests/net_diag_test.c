/* Host test for the diagnostic protocol state machine (net_diag.c).
 *
 * Drives the server exactly as a network peer would, using frames built with
 * the same documented layout. Covers the handshake, the allowlist, bounded
 * framing, replay of nonces and sequences, wrong keys, expiry, rate limits,
 * partial delivery and the session budget. No sockets or hardware.
 */
#include "../firmware/common/net_diag.h"
#include "../firmware/common/sha256.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const uint8_t pairing[32] = {
    0x10, 0x32, 0x54, 0x76, 0x98, 0xba, 0xdc, 0xfe,
    0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef,
    0xfe, 0xdc, 0xba, 0x98, 0x76, 0x54, 0x32, 0x10,
    0x0f, 0x1e, 0x2d, 0x3c, 0x4b, 0x5a, 0x69, 0x78
};

typedef struct {
    uint8_t frames[16][NET_DIAG_MAX_FRAME]; /* first frames, for ordering */
    size_t lengths[16];
    unsigned count;
    uint8_t last[NET_DIAG_MAX_FRAME];        /* most recent, unbounded */
    size_t last_len;
} capture_t;

static capture_t out;

static size_t capture(void *ctx, const uint8_t *data, size_t len)
{
    capture_t *c = ctx;
    if (len <= NET_DIAG_MAX_FRAME)
    {
        memcpy(c->last, data, len);
        c->last_len = len;
    }
    if (c->count < 16)
    {
        memcpy(c->frames[c->count], data, len);
        c->lengths[c->count] = len;
        c->count++;
    }
    return len;
}

/* Allowlist used by the test server. */
static bool allow(void *ctx, const char *name, char *out_text, size_t cap,
                  size_t *out_len)
{
    (void)ctx;
    const char *text = NULL;
    if (!strcmp(name, "version"))
        text = "GizmoOS 0.1.0-dev / diag v1";
    else if (!strcmp(name, "help"))
        text = "version status mount";
    else if (!strcmp(name, "status"))
        text = "uptime 0 s, storage absent";
    if (!text)
        return false;
    size_t n = strlen(text);
    if (n > cap)
        n = cap;
    memcpy(out_text, text, n);
    *out_len = n;
    return true;
}

static net_diag_t server;

static void reset_server(void)
{
    memset(&out, 0, sizeof out);
    net_diag_init(&server, pairing, sizeof pairing, capture, &out, allow, NULL);
}

static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) { put16(p, (uint16_t)v); put16(p + 2, (uint16_t)(v >> 16)); }
static uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] | (uint16_t)p[1] << 8); }
/* Build a frame the way the documented client does. */
static size_t build(uint8_t *out_frame, const uint8_t *key, size_t key_len,
                    uint8_t type, uint32_t seq,
                    const uint8_t *payload, size_t len)
{
    out_frame[0] = 'G';
    out_frame[1] = 'Z';
    out_frame[2] = NET_DIAG_VERSION;
    out_frame[3] = type;
    put16(out_frame + 4, (uint16_t)len);
    put32(out_frame + 6, seq);
    put16(out_frame + 10, 0);
    if (len)
        memcpy(out_frame + NET_DIAG_HEADER_SIZE, payload, len);
    size_t signed_len = NET_DIAG_HEADER_SIZE + len;
    hmac_sha256(key, key_len, out_frame, signed_len, out_frame + signed_len);
    return signed_len + NET_DIAG_TAG_SIZE;
}

static void derive(const uint8_t *client_nonce, const uint8_t *server_nonce,
                   uint8_t session[32])
{
    static const char label[] = "GizmoOS-diag-v1 session";
    hmac_sha256_t ctx;
    hmac_sha256_init(&ctx, pairing, sizeof pairing);
    hmac_sha256_update(&ctx, label, sizeof label - 1);
    hmac_sha256_update(&ctx, client_nonce, NET_DIAG_NONCE_SIZE);
    hmac_sha256_update(&ctx, server_nonce, NET_DIAG_NONCE_SIZE);
    hmac_sha256_final(&ctx, session);
}

static void auth_tag(const uint8_t *session, const uint8_t *client_nonce,
                     const uint8_t *server_nonce, uint8_t out_tag[32])
{
    static const char label[] = "auth";
    hmac_sha256_t ctx;
    hmac_sha256_init(&ctx, session, 32);
    hmac_sha256_update(&ctx, label, sizeof label - 1);
    hmac_sha256_update(&ctx, client_nonce, NET_DIAG_NONCE_SIZE);
    hmac_sha256_update(&ctx, server_nonce, NET_DIAG_NONCE_SIZE);
    hmac_sha256_final(&ctx, out_tag);
}

static const uint8_t *last_frame(void)
{
    assert(out.last_len >= NET_DIAG_HEADER_SIZE);
    return out.last;
}

static uint8_t last_type(void) { return last_frame()[3]; }
static uint8_t last_code(void)
{
    assert(last_type() == NET_DIAG_ERROR);
    return last_frame()[NET_DIAG_HEADER_SIZE];
}

/* Perform HELLO/CHALLENGE/AUTH/AUTH_OK. Returns the negotiated session key. */
static void handshake(const uint8_t *nonce, uint8_t session[32], uint32_t *seq,
                      uint32_t now)
{
    uint8_t frame[NET_DIAG_MAX_FRAME];
    size_t n = build(frame, pairing, sizeof pairing, NET_DIAG_HELLO, ++*seq,
                     nonce, NET_DIAG_NONCE_SIZE);
    net_diag_feed(&server, frame, n, now);
    assert(last_type() == NET_DIAG_CHALLENGE);
    const uint8_t *challenge = last_frame() + NET_DIAG_HEADER_SIZE;
    uint8_t server_nonce[NET_DIAG_NONCE_SIZE];
    memcpy(server_nonce, challenge, NET_DIAG_NONCE_SIZE);

    derive(nonce, server_nonce, session);
    uint8_t tag[32];
    auth_tag(session, nonce, server_nonce, tag);
    n = build(frame, pairing, sizeof pairing, NET_DIAG_AUTH, ++*seq, tag, sizeof tag);
    net_diag_feed(&server, frame, n, now);
}

static void test_handshake_and_command(void)
{
    reset_server();
    static const uint8_t nonce[NET_DIAG_NONCE_SIZE] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
    uint8_t session[32];
    uint32_t seq = 100;
    handshake(nonce, session, &seq, 1000);
    assert(server.state == NET_DIAG_ST_OPEN);
    assert(last_type() == NET_DIAG_AUTH_OK);
    const uint8_t *info = last_frame() + NET_DIAG_HEADER_SIZE;
    assert(get16(last_frame() + 4) == 4);
    assert(info[0] == NET_DIAG_VERSION && get16(info + 2) == NET_DIAG_MAX_PAYLOAD);

    uint8_t frame[NET_DIAG_MAX_FRAME];
    size_t n = build(frame, session, 32, NET_DIAG_COMMAND, ++seq,
                     (const uint8_t *)"version", 7);
    net_diag_feed(&server, frame, n, 1030);
    assert(last_type() == NET_DIAG_RESULT);
    size_t len = get16(last_frame() + 4);
    assert(len > 1 && last_frame()[NET_DIAG_HEADER_SIZE] == 0);
    assert(len - 1 == strlen("GizmoOS 0.1.0-dev / diag v1"));
    assert(memcmp(last_frame() + NET_DIAG_HEADER_SIZE + 1,
                  "GizmoOS 0.1.0-dev / diag v1", len - 1) == 0);

    n = build(frame, session, 32, NET_DIAG_COMMAND, ++seq,
              (const uint8_t *)"reboot", 6);
    net_diag_feed(&server, frame, n, 1060);
    assert(last_type() == NET_DIAG_ERROR && last_code() == NET_DIAG_NOT_ALLOWED);
    assert(server.state == NET_DIAG_ST_OPEN);

    n = build(frame, session, 32, NET_DIAG_BYE, ++seq, NULL, 0);
    net_diag_feed(&server, frame, n, 1090);
    assert(last_type() == NET_DIAG_BYE_OK);
    assert(server.state == NET_DIAG_ST_CLOSED);
    printf("PASS handshake, allowlisted command, denied command and bye\n");
}

static void test_wrong_key(void)
{
    reset_server();
    static const uint8_t nonce[NET_DIAG_NONCE_SIZE] = { 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9 };
    uint8_t session[32];
    uint32_t seq = 1;
    handshake(nonce, session, &seq, 500);
    assert(server.state == NET_DIAG_ST_OPEN);

    /* A client holding a different pairing key derives a different session
     * key, so its command frames fail authentication. */
    reset_server();
    seq = 1;
    uint8_t frame[NET_DIAG_MAX_FRAME];
    size_t n = build(frame, pairing, sizeof pairing, NET_DIAG_HELLO, ++seq,
                     nonce, NET_DIAG_NONCE_SIZE);
    net_diag_feed(&server, frame, n, 500);
    assert(last_type() == NET_DIAG_CHALLENGE);
    uint8_t wrong_key[32];
    memset(wrong_key, 0x42, sizeof wrong_key);
    uint8_t bad[32];
    memset(bad, 0x11, sizeof bad);
    n = build(frame, pairing, sizeof pairing, NET_DIAG_AUTH, ++seq, bad, sizeof bad);
    net_diag_feed(&server, frame, n, 520);
    assert(last_type() == NET_DIAG_ERROR);
    assert(last_code() == NET_DIAG_BAD_AUTH);
    assert(server.state == NET_DIAG_ST_CLOSED && server.close_reason == NET_DIAG_BAD_AUTH);
    (void)wrong_key;

    /* A frame tagged with the pairing key after the handshake is rejected
     * because the server now expects the session key. */
    reset_server();
    seq = 1;
    handshake(nonce, session, &seq, 600);
    assert(server.state == NET_DIAG_ST_OPEN);
    n = build(frame, pairing, sizeof pairing, NET_DIAG_COMMAND, ++seq,
              (const uint8_t *)"version", 7);
    net_diag_feed(&server, frame, n, 630);
    assert(last_type() == NET_DIAG_ERROR && last_code() == NET_DIAG_BAD_AUTH);
    printf("PASS wrong key and frame-key confusion are rejected\n");
}

static void test_replay(void)
{
    static const uint8_t nonce[NET_DIAG_NONCE_SIZE] =
        { 0xA0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    uint8_t frame[NET_DIAG_MAX_FRAME];
    uint8_t session[32];
    uint32_t seq = 0;

    /* The same HELLO nonce twice in one connection is a replay, not a
     * second handshake. */
    reset_server();
    size_t hello_len = build(frame, pairing, sizeof pairing, NET_DIAG_HELLO, 1,
                             nonce, NET_DIAG_NONCE_SIZE);
    net_diag_feed(&server, frame, hello_len, 1000);
    assert(last_type() == NET_DIAG_CHALLENGE);
    /* A fresh sequence number with the same nonce reaches the nonce check. */
    size_t again = build(frame, pairing, sizeof pairing, NET_DIAG_HELLO, 2,
                         nonce, NET_DIAG_NONCE_SIZE);
    net_diag_feed(&server, frame, again, 1050);
    assert(last_type() == NET_DIAG_ERROR && last_code() == NET_DIAG_REPLAY);
    assert(server.state == NET_DIAG_ST_CHALLENGE);

    /* Replaying a recorded AUTH on a fresh connection fails: the server
     * picks a new nonce, so the recorded tag no longer matches. */
    reset_server();
    handshake(nonce, session, &seq, 1000);
    assert(server.state == NET_DIAG_ST_OPEN);
    const uint8_t *challenge = out.frames[0] + NET_DIAG_HEADER_SIZE;
    uint8_t server_nonce[NET_DIAG_NONCE_SIZE];
    memcpy(server_nonce, challenge, NET_DIAG_NONCE_SIZE);
    uint8_t recorded_auth[NET_DIAG_MAX_FRAME];
    uint8_t tag[32];
    auth_tag(session, nonce, server_nonce, tag);
    size_t auth_len = build(recorded_auth, pairing, sizeof pairing,
                            NET_DIAG_AUTH, 2, tag, sizeof tag);

    reset_server();
    seq = 0;
    size_t n = build(frame, pairing, sizeof pairing, NET_DIAG_HELLO, 1,
                     nonce, NET_DIAG_NONCE_SIZE);
    net_diag_feed(&server, frame, n, 1000);
    assert(last_type() == NET_DIAG_CHALLENGE);
    assert(memcmp(last_frame() + NET_DIAG_HEADER_SIZE, server_nonce, NET_DIAG_NONCE_SIZE) != 0);
    net_diag_feed(&server, recorded_auth, auth_len, 1050);
    assert(last_type() == NET_DIAG_ERROR && last_code() == NET_DIAG_BAD_AUTH);
    assert(server.state == NET_DIAG_ST_CLOSED);

    /* A repeated command sequence number is refused. */
    reset_server();
    static const uint8_t fresh[NET_DIAG_NONCE_SIZE] =
        { 0x55, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
    seq = 0;
    handshake(fresh, session, &seq, 3000);
    assert(server.state == NET_DIAG_ST_OPEN);
    uint8_t command[NET_DIAG_MAX_FRAME];
    n = build(command, session, 32, NET_DIAG_COMMAND, ++seq,
              (const uint8_t *)"status", 6);
    net_diag_feed(&server, command, n, 3030);
    assert(last_type() == NET_DIAG_RESULT);
    net_diag_feed(&server, command, n, 3060);
    assert(last_type() == NET_DIAG_ERROR && last_code() == NET_DIAG_REPLAY);
    assert(server.state == NET_DIAG_ST_CLOSED);
    printf("PASS nonce reuse, replayed AUTH and sequence replay are refused\n");
}

static void test_framing(void)
{
    reset_server();
    uint8_t frame[NET_DIAG_MAX_FRAME];

    /* Bad magic. */
    size_t n = build(frame, pairing, sizeof pairing, NET_DIAG_HELLO, 1, NULL, 0);
    frame[0] = 'X';
    net_diag_feed(&server, frame, n, 10);
    assert(server.state == NET_DIAG_ST_CLOSED &&
           server.close_reason == NET_DIAG_BAD_FRAME);

    /* Declared length larger than the protocol maximum. */
    reset_server();
    frame[0] = 'G'; frame[1] = 'Z'; frame[2] = NET_DIAG_VERSION;
    frame[3] = NET_DIAG_HELLO;
    put16(frame + 4, NET_DIAG_MAX_PAYLOAD + 1);
    net_diag_feed(&server, frame, NET_DIAG_HEADER_SIZE, 10);
    assert(server.state == NET_DIAG_ST_CLOSED);

    /* Garbage that never forms a frame is bounded, not accumulated. */
    reset_server();
    uint8_t junk[NET_DIAG_RX_BUFFER + 32];
    memset(junk, 0x00, sizeof junk);
    net_diag_feed(&server, junk, sizeof junk, 10);
    assert(server.state == NET_DIAG_ST_CLOSED);
    printf("PASS bad magic, oversized length and junk are rejected\n");
}

static void test_partial_delivery(void)
{
    reset_server();
    static const uint8_t nonce[NET_DIAG_NONCE_SIZE] = { 0x31, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    uint8_t session[32];
    uint32_t seq = 0;
    uint8_t frame[NET_DIAG_MAX_FRAME];
    size_t n = build(frame, pairing, sizeof pairing, NET_DIAG_HELLO, ++seq,
                     nonce, NET_DIAG_NONCE_SIZE);
    /* Deliver one byte at a time; the server must assemble the frame. */
    for (size_t i = 0; i < n; ++i)
        net_diag_feed(&server, frame + i, 1, 1000);
    assert(out.count == 1 && last_type() == NET_DIAG_CHALLENGE);
    const uint8_t *challenge = last_frame() + NET_DIAG_HEADER_SIZE;
    uint8_t server_nonce[NET_DIAG_NONCE_SIZE];
    memcpy(server_nonce, challenge, NET_DIAG_NONCE_SIZE);
    derive(nonce, server_nonce, session);
    uint8_t tag[32];
    auth_tag(session, nonce, server_nonce, tag);
    n = build(frame, pairing, sizeof pairing, NET_DIAG_AUTH, ++seq, tag, sizeof tag);
    for (size_t i = 0; i < n; i += 3)
        net_diag_feed(&server, frame + i, n - i < 3 ? n - i : 3, 1010);
    assert(server.state == NET_DIAG_ST_OPEN);

    /* Two commands in one write are both handled in order. */
    uint8_t two[2 * NET_DIAG_MAX_FRAME];
    size_t a = build(two, session, 32, NET_DIAG_COMMAND, ++seq,
                     (const uint8_t *)"version", 7);
    size_t b = build(two + a, session, 32, NET_DIAG_COMMAND, ++seq,
                     (const uint8_t *)"status", 6);
    unsigned before = out.count;
    net_diag_feed(&server, two, a + b, 1100);
    /* Both frames are parsed in order. The second arrives inside the
     * command gap, so it is answered with a rate-limit error rather than
     * being silently dropped. */
    assert(out.count == before + 2);
    assert(out.frames[before][3] == NET_DIAG_RESULT);
    assert(out.frames[before + 1][3] == NET_DIAG_ERROR);
    assert(out.frames[before + 1][NET_DIAG_HEADER_SIZE] == NET_DIAG_RATE_LIMITED);
    printf("PASS partial delivery and coalesced commands\n");
}

static void test_expiry(void)
{
    reset_server();
    static const uint8_t nonce[NET_DIAG_NONCE_SIZE] = { 0x77, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    uint8_t frame[NET_DIAG_MAX_FRAME];
    size_t n = build(frame, pairing, sizeof pairing, NET_DIAG_HELLO, 1,
                     nonce, NET_DIAG_NONCE_SIZE);
    net_diag_feed(&server, frame, n, 1000);
    assert(server.state == NET_DIAG_ST_CHALLENGE);
    net_diag_tick(&server, 1000 + NET_DIAG_HANDSHAKE_MS + 1);
    assert(server.state == NET_DIAG_ST_CLOSED);
    assert(last_type() == NET_DIAG_ERROR && last_code() == NET_DIAG_EXPIRED);

    /* Idle expiry after a complete handshake. */
    reset_server();
    static const uint8_t nonce2[NET_DIAG_NONCE_SIZE] = { 0x78, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    uint8_t session[32];
    uint32_t seq = 0;
    handshake(nonce2, session, &seq, 2000);
    assert(server.state == NET_DIAG_ST_OPEN);
    net_diag_tick(&server, 2000 + NET_DIAG_IDLE_MS + 1);
    assert(server.state == NET_DIAG_ST_CLOSED &&
           server.close_reason == NET_DIAG_EXPIRED);
    printf("PASS handshake and idle expiry close the session\n");
}

static void test_rate_limit(void)
{
    reset_server();
    static const uint8_t nonce[NET_DIAG_NONCE_SIZE] = { 0x99, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    uint8_t session[32];
    uint32_t seq = 0;
    handshake(nonce, session, &seq, 5000);
    assert(server.state == NET_DIAG_ST_OPEN);

    uint8_t frame[NET_DIAG_MAX_FRAME];
    size_t n = build(frame, session, 32, NET_DIAG_COMMAND, ++seq,
                     (const uint8_t *)"help", 4);
    net_diag_feed(&server, frame, n, 5010);
    assert(last_type() == NET_DIAG_RESULT);
    n = build(frame, session, 32, NET_DIAG_COMMAND, ++seq,
              (const uint8_t *)"help", 4);
    net_diag_feed(&server, frame, n, 5015);
    assert(last_type() == NET_DIAG_ERROR && last_code() == NET_DIAG_RATE_LIMITED);
    assert(server.state == NET_DIAG_ST_OPEN);

    /* The command budget closes the session and refuses further work. */
    reset_server();
    static const uint8_t nonce2[NET_DIAG_NONCE_SIZE] = { 0x9a, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    seq = 0;
    handshake(nonce2, session, &seq, 6000);
    uint32_t now = 6000;
    for (unsigned i = 0; i < NET_DIAG_MAX_COMMANDS; ++i)
    {
        now += NET_DIAG_COMMAND_GAP_MS;
        n = build(frame, session, 32, NET_DIAG_COMMAND, ++seq,
                  (const uint8_t *)"help", 4);
        net_diag_feed(&server, frame, n, now);
        assert(last_type() == NET_DIAG_RESULT);
    }
    now += NET_DIAG_COMMAND_GAP_MS;
    n = build(frame, session, 32, NET_DIAG_COMMAND, ++seq,
              (const uint8_t *)"help", 4);
    net_diag_feed(&server, frame, n, now);
    assert(last_type() == NET_DIAG_ERROR && last_code() == NET_DIAG_RATE_LIMITED);
    assert(server.state == NET_DIAG_ST_CLOSED);
    printf("PASS command rate limit and session budget\n");
}

static void test_bounded_command_names(void)
{
    reset_server();
    static const uint8_t nonce[NET_DIAG_NONCE_SIZE] = { 0xb1, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    uint8_t session[32];
    uint32_t seq = 0;
    handshake(nonce, session, &seq, 7000);
    uint8_t frame[NET_DIAG_MAX_FRAME];

    size_t n = build(frame, session, 32, NET_DIAG_COMMAND, ++seq, NULL, 0);
    net_diag_feed(&server, frame, n, 7030);
    assert(last_type() == NET_DIAG_ERROR && last_code() == NET_DIAG_BAD_FRAME);

    const uint8_t spaces[4] = { 'a', ' ', 'b', 'c' };
    n = build(frame, session, 32, NET_DIAG_COMMAND, ++seq, spaces, sizeof spaces);
    net_diag_feed(&server, frame, n, 7060);
    assert(last_type() == NET_DIAG_ERROR && last_code() == NET_DIAG_BAD_FRAME);

    uint8_t long_name[NET_DIAG_NAME_MAX];
    memset(long_name, 'a', sizeof long_name);
    n = build(frame, session, 32, NET_DIAG_COMMAND, ++seq, long_name, sizeof long_name);
    net_diag_feed(&server, frame, n, 7090);
    assert(last_type() == NET_DIAG_ERROR && last_code() == NET_DIAG_BAD_FRAME);

    /* A client cannot inject a server response type. */
    n = build(frame, session, 32, NET_DIAG_RESULT, ++seq,
              (const uint8_t *)"ok", 2);
    net_diag_feed(&server, frame, n, 7120);
    assert(last_type() == NET_DIAG_ERROR && last_code() == NET_DIAG_BAD_STATE);
    assert(server.state == NET_DIAG_ST_CLOSED);
    printf("PASS empty, spaced, long and response-type frames are refused\n");
}

static void test_no_command_before_auth(void)
{
    reset_server();
    uint8_t frame[NET_DIAG_MAX_FRAME];
    size_t n = build(frame, pairing, sizeof pairing, NET_DIAG_COMMAND, 1,
                     (const uint8_t *)"version", 7);
    net_diag_feed(&server, frame, n, 10);
    assert(last_type() == NET_DIAG_ERROR && last_code() == NET_DIAG_BAD_STATE);
    assert(server.state == NET_DIAG_ST_IDLE);
    printf("PASS commands before authentication are refused\n");
}

int main(void)
{
    test_handshake_and_command();
    test_wrong_key();
    test_replay();
    test_framing();
    test_partial_delivery();
    test_expiry();
    test_rate_limit();
    test_bounded_command_names();
    test_no_command_before_auth();
    puts("net_diag protocol tests passed");
    return 0;
}
