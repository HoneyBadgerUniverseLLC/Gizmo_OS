/* Loopback harness for the diagnostic protocol: the real net_diag.c server
 * behind a 127.0.0.1 TCP socket.
 *
 * Test-only. It binds an ephemeral port on the loopback interface, prints
 * "READY <port>", serves one connection at a time, and answers an allowlist
 * of synthetic diagnostics. The Mac client (tools/gizmo_diag.py) drives it,
 * so the client and the firmware protocol code are exercised against each
 * other without a device or an external network.
 *
 * Usage: net_diag_loopback --key-file <path to 32 raw bytes>
 */
#define _POSIX_C_SOURCE 200809L
#include "../firmware/common/net_diag.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t stopping;

static void on_signal(int sig)
{
    (void)sig;
    stopping = 1;
}

static uint32_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)((uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u);
}

static int client_fd = -1;

static size_t send_bytes(void *ctx, const uint8_t *data, size_t len)
{
    (void)ctx;
    if (client_fd < 0)
        return 0;
    size_t sent = 0;
    while (sent < len)
    {
        ssize_t n = send(client_fd, data + sent, len - sent, 0);
        if (n <= 0)
            return sent;
        sent += (size_t)n;
    }
    return sent;
}

static bool allow(void *ctx, const char *name, char *out, size_t cap,
                  size_t *out_len)
{
    (void)ctx;
    const char *text = NULL;
    if (!strcmp(name, "version"))
        text = "GizmoOS 0.1.0-dev / native kernel / diag v1";
    else if (!strcmp(name, "help"))
        text = "version status mount";
    else if (!strcmp(name, "status"))
        text = "uptime 0 s, storage absent, loopback harness";
    else if (!strcmp(name, "mount"))
        text = "GizmoOS storage v1.0: no USB media";
    if (!text)
        return false;
    size_t n = strlen(text);
    if (n > cap)
        n = cap;
    memcpy(out, text, n);
    *out_len = n;
    return true;
}

static bool load_key(const char *path, uint8_t key[32])
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    size_t n = fread(key, 1, 32, f);
    int extra = fgetc(f);
    fclose(f);
    return n == 32 && extra == EOF;
}

int main(int argc, char **argv)
{
    const char *key_path = NULL;
    for (int i = 1; i < argc; ++i)
    {
        if (!strcmp(argv[i], "--key-file") && i + 1 < argc)
            key_path = argv[++i];
        else
        {
            fprintf(stderr, "usage: %s --key-file PATH\n", argv[0]);
            return 2;
        }
    }
    uint8_t key[32];
    if (!key_path || !load_key(key_path, key))
    {
        fprintf(stderr, "loopback: a 32-byte key file is required\n");
        return 2;
    }

    signal(SIGPIPE, SIG_IGN);
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0)
        return 1;
    int yes = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(0x7f000001u) /* IPv4 loopback */;
    addr.sin_port = 0;
    if (bind(listener, (struct sockaddr *)&addr, sizeof addr) < 0 ||
        listen(listener, 4) < 0)
    {
        fprintf(stderr, "loopback: bind/listen failed\n");
        return 1;
    }
    socklen_t len = sizeof addr;
    if (getsockname(listener, (struct sockaddr *)&addr, &len) < 0)
        return 1;
    printf("READY %u\n", (unsigned)ntohs(addr.sin_port));
    fflush(stdout);

    while (!stopping)
    {
        client_fd = accept(listener, NULL, NULL);
        if (client_fd < 0)
            continue;
        struct timeval tv = { 0, 200000 };
        setsockopt(client_fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);

        net_diag_t diag;
        net_diag_init(&diag, key, sizeof key, send_bytes, NULL, allow, NULL);
        uint8_t buf[256];
        while (!stopping && diag.state != NET_DIAG_ST_CLOSED)
        {
            ssize_t n = recv(client_fd, buf, sizeof buf, 0);
            if (n > 0)
                net_diag_feed(&diag, buf, (size_t)n, now_ms());
            else if (n == 0)
                break;
            else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
                break;
            else
                net_diag_tick(&diag, now_ms());
        }
        close(client_fd);
        client_fd = -1;
    }
    close(listener);
    return 0;
}
