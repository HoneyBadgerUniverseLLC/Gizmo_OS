/* SHA-256 and HMAC-SHA256 for the GizmoOS diagnostic protocol.
 *
 * Portable C99, no allocation, no global state. Implemented from FIPS 180-4
 * and RFC 2104 because the diagnostic path must build identically on the
 * development host and the RP2350. Verified against the published SHA-256
 * and RFC 4231 HMAC test vectors in tests/sha256_test.c.
 *
 * This is a narrow session primitive, not a TLS replacement. Any use beyond
 * the bounded diagnostic protocol needs review.
 */
#ifndef GIZMO_SHA256_H
#define GIZMO_SHA256_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SHA256_DIGEST_SIZE 32u
#define SHA256_BLOCK_SIZE 64u
#define HMAC_SHA256_SIZE 32u

typedef struct {
    uint32_t state[8];
    uint64_t bits;
    uint8_t block[SHA256_BLOCK_SIZE];
    size_t used;
} sha256_t;

typedef struct {
    sha256_t inner;
    sha256_t outer;
} hmac_sha256_t;

void sha256_init(sha256_t *ctx);
void sha256_update(sha256_t *ctx, const void *data, size_t len);
void sha256_final(sha256_t *ctx, uint8_t out[SHA256_DIGEST_SIZE]);
void sha256(const void *data, size_t len, uint8_t out[SHA256_DIGEST_SIZE]);

void hmac_sha256_init(hmac_sha256_t *ctx,
                      const uint8_t *key, size_t key_len);
void hmac_sha256_update(hmac_sha256_t *ctx, const void *data, size_t len);
void hmac_sha256_final(hmac_sha256_t *ctx, uint8_t out[HMAC_SHA256_SIZE]);
void hmac_sha256(const uint8_t *key, size_t key_len,
                 const void *data, size_t len,
                 uint8_t out[HMAC_SHA256_SIZE]);

/* Length-independent comparison; returns true when equal. */
bool hmac_safe_equal(const uint8_t *a, const uint8_t *b, size_t len);

#endif /* GIZMO_SHA256_H */
