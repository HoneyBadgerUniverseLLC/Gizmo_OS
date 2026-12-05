#ifndef GIZMO_TLS_STREAM_H
#define GIZMO_TLS_STREAM_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Byte-oriented nonblocking transport; return -1 on retry, -2 on failure.
 * Receive returns 0 only for TCP EOF. */
typedef int (*tls_io_fn)(void *,unsigned char *,size_t);
typedef int (*tls_send_fn)(void *,const unsigned char *,size_t);
bool tls_set_clock(uint64_t unix_time);
bool tls_clock_ready(void);
bool tls_start(const char *host,tls_send_fn send,tls_io_fn recv,void *ctx);
int tls_handshake(void); /* 1 verified, 0 retry, -1 failed */
int tls_write(const uint8_t *p,size_t n); /* 0 retry, -1 failed, n success */
int tls_read(uint8_t *p,size_t n); /* -1 fail, -2 retry, 0 authenticated EOF */
void tls_reset(void);
int tls_last_error(void);
uint32_t tls_verify_flags(void);
#endif
