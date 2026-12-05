/* GizmoOS direct-connection link. See net_link.h.
 *
 * All calls into lwIP happen from the RIA main loop, the same single
 * context that services the 65C02 bus, so there are no cross-core locks.
 * Every buffer is static and bounded: two connections, no heap use by the
 * protocol code, and a send that cannot be queued closes the session
 * instead of growing.
 */
#include "net_link.h"

#if defined(GIZMO_NET_DIAG)

#include <pico/cyw43_arch.h>
#include <pico/stdlib.h>
#include <lwip/ip4_addr.h>
#include <lwip/ip_addr.h>
#include <lwip/netif.h>
#include <lwip/pbuf.h>
#include <lwip/tcp.h>
#include <stdio.h>
#include <string.h>

#if defined(__has_include)
#if __has_include("net_credentials.h")
#include "net_credentials.h"
#define GIZMO_HAVE_CREDENTIALS 1
#endif
#endif

#ifndef GIZMO_HAVE_CREDENTIALS
#error "GIZMO_NET_DIAG needs firmware/ria/net_credentials.h (see net_credentials.example.h)"
#endif

#define LINK_CONNECTIONS 2
#define LINK_POLL_MS 20
#define LINK_CONNECT_TIMEOUT_MS 15000
#define LINK_BACKOFF_MIN_MS 2000
#define LINK_BACKOFF_MAX_MS 60000

typedef struct {
    bool used;
    struct tcp_pcb *pcb;
    net_diag_t diag;
} link_conn_t;

typedef enum {
    LINK_ST_WIFI_IDLE,
    LINK_ST_WIFI_CONNECTING,
    LINK_ST_WIFI_UP,
    LINK_ST_WIFI_BACKOFF
} link_state_t;

static const uint8_t pairing[NET_DIAG_TAG_SIZE] = GIZMO_DIAG_KEY;
static net_diag_command_fn command_fn;
static void *command_ctx;
static struct tcp_pcb *listener;
static link_conn_t conns[LINK_CONNECTIONS];
static link_state_t state;
static uint32_t connect_started;
static uint32_t backoff_ms = LINK_BACKOFF_MIN_MS;
static uint32_t retry_at;
static uint32_t last_poll;
static char address_text[16] = "0.0.0.0";

static void copy_address(void)
{
    const ip4_addr_t *addr = netif_ip4_addr(netif_default);
    if (!addr)
        return;
    snprintf(address_text, sizeof address_text, "%u.%u.%u.%u",
             (unsigned)ip4_addr1(addr), (unsigned)ip4_addr2(addr),
             (unsigned)ip4_addr3(addr), (unsigned)ip4_addr4(addr));
}

static size_t tcp_send(void *ctx, const uint8_t *data, size_t len)
{
    link_conn_t *conn = ctx;
    if (!conn->used || !conn->pcb || !len)
        return 0;
    if (tcp_sndbuf(conn->pcb) < len)
        return 0; /* caller closes the session rather than buffering */
    if (tcp_write(conn->pcb, data, (u16_t)len, TCP_WRITE_FLAG_COPY) != ERR_OK)
        return 0;
    tcp_output(conn->pcb);
    return len;
}

static void conn_close(link_conn_t *conn)
{
    if (!conn->used)
        return;
    if (conn->pcb)
    {
        tcp_arg(conn->pcb, NULL);
        tcp_recv(conn->pcb, NULL);
        tcp_err(conn->pcb, NULL);
        tcp_close(conn->pcb);
        conn->pcb = NULL;
    }
    memset(&conn->diag, 0, sizeof conn->diag);
    conn->used = false;
}

static err_t on_recv(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err)
{
    link_conn_t *conn = arg;
    if (!conn || !conn->used)
    {
        if (p)
            pbuf_free(p);
        return ERR_ABRT;
    }
    if (!p)
    {
        conn_close(conn);
        return ERR_OK;
    }
    if (err != ERR_OK)
    {
        pbuf_free(p);
        conn_close(conn);
        return ERR_ABRT;
    }

    uint8_t chunk[128];
    u16_t offset = 0;
    while (offset < p->tot_len)
    {
        u16_t take = p->tot_len - offset;
        if (take > sizeof chunk)
            take = sizeof chunk;
        pbuf_copy_partial(p, chunk, take, offset);
        net_diag_feed(&conn->diag, chunk, take, to_ms_since_boot(get_absolute_time()));
        offset += take;
        if (conn->diag.state == NET_DIAG_ST_CLOSED)
        {
            pbuf_free(p);
            conn_close(conn);
            return ERR_ABRT;
        }
    }
    tcp_recved(pcb, p->tot_len);
    pbuf_free(p);
    return ERR_OK;
}

static void on_err(void *arg, err_t err)
{
    (void)err;
    link_conn_t *conn = arg;
    if (conn)
    {
        /* The pcb is already gone; only release the slot. */
        conn->pcb = NULL;
        conn->used = false;
    }
}

static err_t on_accept(void *arg, struct tcp_pcb *pcb, err_t err)
{
    (void)arg;
    if (err != ERR_OK || !pcb)
        return ERR_VAL;
    for (unsigned i = 0; i < LINK_CONNECTIONS; ++i)
    {
        if (conns[i].used)
            continue;
        link_conn_t *conn = &conns[i];
        memset(conn, 0, sizeof *conn);
        conn->used = true;
        conn->pcb = pcb;
        net_diag_init(&conn->diag, pairing, NET_DIAG_TAG_SIZE,
                      tcp_send, conn, command_fn, command_ctx);
        tcp_arg(pcb, conn);
        tcp_recv(pcb, on_recv);
        tcp_err(pcb, on_err);
        return ERR_OK;
    }
    tcp_abort(pcb);
    return ERR_ABRT;
}

static void service_connections(void)
{
    uint32_t now = to_ms_since_boot(get_absolute_time());
    for (unsigned i = 0; i < LINK_CONNECTIONS; ++i)
    {
        if (!conns[i].used)
            continue;
        net_diag_tick(&conns[i].diag, now);
        if (conns[i].diag.state == NET_DIAG_ST_CLOSED)
            conn_close(&conns[i]);
    }
}

static void advance_wifi(uint32_t now)
{
    switch (state)
    {
    case LINK_ST_WIFI_IDLE:
        if (cyw43_arch_wifi_connect_async(GIZMO_WIFI_SSID,
                                          GIZMO_WIFI_PASSWORD,
                                          GIZMO_WIFI_AUTH) == 0)
        {
            state = LINK_ST_WIFI_CONNECTING;
            connect_started = now;
        }
        else
        {
            state = LINK_ST_WIFI_BACKOFF;
            retry_at = now + backoff_ms;
        }
        return;
    case LINK_ST_WIFI_CONNECTING:
        if (cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA) == CYW43_LINK_UP)
        {
            state = LINK_ST_WIFI_UP;
            backoff_ms = LINK_BACKOFF_MIN_MS;
            copy_address();
        }
        else if (now - connect_started > LINK_CONNECT_TIMEOUT_MS)
        {
            state = LINK_ST_WIFI_BACKOFF;
            retry_at = now + backoff_ms;
            backoff_ms = backoff_ms * 2 > LINK_BACKOFF_MAX_MS
                ? LINK_BACKOFF_MAX_MS : backoff_ms * 2;
        }
        return;
    case LINK_ST_WIFI_UP:
        if (cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA) != CYW43_LINK_UP)
        {
            /* Drop every session with the link and start over. */
            for (unsigned i = 0; i < LINK_CONNECTIONS; ++i)
                conn_close(&conns[i]);
            snprintf(address_text, sizeof address_text, "0.0.0.0");
            state = LINK_ST_WIFI_BACKOFF;
            retry_at = now + backoff_ms;
        }
        return;
    case LINK_ST_WIFI_BACKOFF:
        if ((int32_t)(now - retry_at) >= 0)
            state = LINK_ST_WIFI_IDLE;
        return;
    }
}

bool net_link_init(net_diag_command_fn command, void *command_ctx_in)
{
    if (!command)
        return false;
    command_fn = command;
    command_ctx = command_ctx_in;

    if (cyw43_arch_init() != 0)
    {
        state = LINK_ST_WIFI_BACKOFF;
        retry_at = to_ms_since_boot(get_absolute_time()) + LINK_BACKOFF_MAX_MS;
        return true; /* report through status, keep the machine booted */
    }
    cyw43_arch_enable_sta_mode();

    struct tcp_pcb *pcb = tcp_new_ip_type(IPADDR_TYPE_ANY);
    if (!pcb)
        return false;
    if (tcp_bind(pcb, IP_ADDR_ANY, NET_DIAG_PORT) != ERR_OK)
    {
        tcp_close(pcb);
        return false;
    }
    listener = tcp_listen_with_backlog(pcb, 2);
    if (!listener)
    {
        tcp_close(pcb);
        return false;
    }
    tcp_accept(listener, on_accept);
    state = LINK_ST_WIFI_IDLE;
    return true;
}

void net_link_task(void)
{
    uint32_t now = to_ms_since_boot(get_absolute_time());
    if (now - last_poll < LINK_POLL_MS)
        return;
    last_poll = now;

    cyw43_arch_lwip_begin();
    cyw43_arch_poll();
    advance_wifi(now);
    service_connections();
    cyw43_arch_lwip_end();
}

const char *net_link_status(void)
{
    static char text[96];
    const char *state_name = "idle";
    switch (state)
    {
    case LINK_ST_WIFI_CONNECTING: state_name = "connecting"; break;
    case LINK_ST_WIFI_UP: state_name = "up"; break;
    case LINK_ST_WIFI_BACKOFF: state_name = "retrying"; break;
    default: state_name = "idle"; break;
    }
    snprintf(text, sizeof text, "wifi %s %s port %u", state_name,
             address_text, (unsigned)NET_DIAG_PORT);
    return text;
}

const char *net_link_address(void)
{
    return address_text;
}

#endif /* GIZMO_NET_DIAG */
