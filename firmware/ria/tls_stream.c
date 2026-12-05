#include "tls_stream.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include "mbedtls/entropy.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/platform.h"
#include "mbedtls/platform_util.h"
#include "mbedtls/platform_time.h"
#include "mbedtls/memory_buffer_alloc.h"
#include "gizmo_tls_roots.h"
#include <pico/stdlib.h>
#include <string.h>
static unsigned char arena[160*1024] __attribute__((aligned(8)));
static bool arena_ready,active,verified,clock_set;
static uint64_t base,base_us;
static mbedtls_ssl_context ssl;
static mbedtls_ssl_config conf;
static mbedtls_x509_crt roots;
static mbedtls_entropy_context entropy;
static mbedtls_ctr_drbg_context rng;
static tls_send_fn tx;
static tls_io_fn rx;
static void *opaque;
static int last_error;
static uint32_t flags;
static uint8_t pending[128];
static size_t pending_len;
mbedtls_ms_time_t mbedtls_ms_time(void) { return (mbedtls_ms_time_t)(time_us_64()/1000u); }
static mbedtls_time_t clock_now(mbedtls_time_t *out) {
    mbedtls_time_t t=(mbedtls_time_t)(base+(time_us_64()-base_us)/1000000u);
    if(out) *out=t;
    return t;
}
bool tls_clock_ready(void) {
    return clock_set && time_us_64()-base_us<86400000000ULL;
}
bool tls_set_clock(uint64_t t) {
    /* Trust only a recent owner-supplied UTC clock, no unauthenticated NTP. */
    if(active || t<1767225600ULL || t>4102444799ULL ||
       (uint64_t)(mbedtls_time_t)t!=t || (mbedtls_time_t)t<0) return false;
    base=t; base_us=time_us_64(); clock_set=true;
    mbedtls_platform_set_time(clock_now); return true;
}
int tls_last_error(void) { return last_error; }
uint32_t tls_verify_flags(void) { return flags; }
static int bio_send(void *ctx,const unsigned char *b,size_t n) {
    (void)ctx;
    int r=tx(opaque,b,n);
    return r==-1?MBEDTLS_ERR_SSL_WANT_WRITE:r==-2?MBEDTLS_ERR_SSL_INTERNAL_ERROR:r;
}
static int bio_recv(void *ctx,unsigned char *b,size_t n) {
    (void)ctx;
    int r=rx(opaque,b,n);
    return r==-1?MBEDTLS_ERR_SSL_WANT_READ:r==-2?MBEDTLS_ERR_SSL_INTERNAL_ERROR:r;
}
void tls_reset(void) {
    if(active) {
        mbedtls_ssl_free(&ssl); mbedtls_ssl_config_free(&conf);
        mbedtls_x509_crt_free(&roots); mbedtls_ctr_drbg_free(&rng);
        mbedtls_entropy_free(&entropy);
    }
    active=verified=false; pending_len=0;
    mbedtls_platform_zeroize(pending,sizeof pending);
}
bool tls_start(const char *host,tls_send_fn send,tls_io_fn recv,void *ctx) {
    tls_reset(); last_error=0; flags=0;
    if(!tls_clock_ready()) return false;
    if(!arena_ready) { mbedtls_memory_buffer_alloc_init(arena,sizeof arena); arena_ready=true; }
    mbedtls_ssl_init(&ssl); mbedtls_ssl_config_init(&conf);
    mbedtls_x509_crt_init(&roots); mbedtls_entropy_init(&entropy); mbedtls_ctr_drbg_init(&rng);
    active=true; tx=send; rx=recv; opaque=ctx;
    int r;
    for(unsigned i=0;i<gizmo_tls_root_count;i++) {
        r=mbedtls_x509_crt_parse_der(&roots,gizmo_tls_roots[i].data,gizmo_tls_roots[i].len);
        if(r) goto fail;
    }
    r=mbedtls_ctr_drbg_seed(&rng,mbedtls_entropy_func,&entropy,
                          (const unsigned char*)"GizmoOS TLS",11);
    if(r) goto fail;
    r=mbedtls_ssl_config_defaults(&conf,MBEDTLS_SSL_IS_CLIENT,MBEDTLS_SSL_TRANSPORT_STREAM,MBEDTLS_SSL_PRESET_DEFAULT);
    if(r) goto fail;
    mbedtls_ssl_conf_authmode(&conf,MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&conf,&roots,NULL);
    mbedtls_ssl_conf_rng(&conf,mbedtls_ctr_drbg_random,&rng);
    static const int suites[]={MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256,
        MBEDTLS_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,
        MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384,
        MBEDTLS_TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384,0};
    mbedtls_ssl_conf_ciphersuites(&conf,suites);
    r=mbedtls_ssl_setup(&ssl,&conf); if(r) goto fail;
    r=mbedtls_ssl_set_hostname(&ssl,host); if(r) goto fail;
    mbedtls_ssl_set_bio(&ssl,NULL,bio_send,bio_recv,NULL);
    return true;
fail:
    last_error=r; tls_reset(); return false;
}
static bool retry(int r) { return r==MBEDTLS_ERR_SSL_WANT_READ||r==MBEDTLS_ERR_SSL_WANT_WRITE; }
int tls_handshake(void) {
    if(!active||!tls_clock_ready()) return -1;
    if(verified) return 1;
    int r=mbedtls_ssl_handshake(&ssl);
    if(retry(r)) return 0;
    flags=mbedtls_ssl_get_verify_result(&ssl);
    if(r||flags||!mbedtls_ssl_get_peer_cert(&ssl)) { last_error=r; return -1; }
    verified=true; return 1;
}
int tls_write(const uint8_t *p,size_t n) {
    if(!verified||!tls_clock_ready()||!n||n>sizeof pending) return -1;
    if(pending_len) { if(pending_len!=n||memcmp(pending,p,n)) return -1; }
    else { memcpy(pending,p,n); pending_len=n; }
    int r=mbedtls_ssl_write(&ssl,pending,pending_len);
    if(retry(r)) return 0;
    if(r!=(int)n) { last_error=r; return -1; }
    pending_len=0; mbedtls_platform_zeroize(pending,sizeof pending);
    return r;
}
int tls_read(uint8_t *p,size_t n) {
    if(!verified||!tls_clock_ready()) return -1;
    int r=mbedtls_ssl_read(&ssl,p,n);
    if(retry(r)) return -2;
    if(r==MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) return 0;
    /* A bare TCP FIN is NOT authenticated TLS EOF. */
    if(r<=0) { last_error=r; return -1; }
    return r;
}
