/* Host test for the diagnostic protocol's SHA-256 and HMAC-SHA256.
 *
 * Uses the published FIPS 180-4 SHA-256 examples and the RFC 4231 test
 * vectors for HMAC-SHA256, plus incremental versus one-shot equality and the
 * constant-time comparison helper.
 */
#include "../firmware/common/sha256.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void hex(const uint8_t *in, size_t len, char *out)
{
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < len; ++i)
    {
        out[2 * i] = digits[in[i] >> 4];
        out[2 * i + 1] = digits[in[i] & 0x0F];
    }
    out[2 * len] = 0;
}

static void expect_sha(const char *message, const char *expected)
{
    uint8_t digest[SHA256_DIGEST_SIZE];
    char text[2 * SHA256_DIGEST_SIZE + 1];
    sha256(message, strlen(message), digest);
    hex(digest, sizeof digest, text);
    assert(strcmp(text, expected) == 0);
}

static void test_sha256_vectors(void)
{
    expect_sha("",
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    expect_sha("abc",
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    expect_sha("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
        "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    printf("PASS SHA-256 FIPS 180-4 vectors\n");
}

static void test_incremental(void)
{
    /* Feeding one byte at a time, and across the 64-byte block boundary,
     * must match the one-shot digest. */
    uint8_t big[200];
    for (unsigned i = 0; i < sizeof big; ++i)
        big[i] = (uint8_t)(i * 7 + 3);
    uint8_t one[32], many[32];
    sha256(big, sizeof big, one);

    sha256_t ctx;
    sha256_init(&ctx);
    for (size_t i = 0; i < sizeof big; ++i)
        sha256_update(&ctx, big + i, 1);
    sha256_final(&ctx, many);
    assert(memcmp(one, many, 32) == 0);

    /* 55/56/64-byte boundary cases exercise both padding paths. */
    for (size_t len = 54; len <= 66; ++len)
    {
        uint8_t a[32], b[32];
        sha256(big, len, a);
        sha256_init(&ctx);
        sha256_update(&ctx, big, len / 2);
        sha256_update(&ctx, big + len / 2, len - len / 2);
        sha256_final(&ctx, b);
        assert(memcmp(a, b, 32) == 0);
    }
    printf("PASS incremental SHA-256 across block and padding boundaries\n");
}

static void test_hmac_vectors(void)
{
    /* RFC 4231 test case 1: key 0x0b x20, data "Hi There". */
    uint8_t key[20];
    memset(key, 0x0b, sizeof key);
    uint8_t tag[HMAC_SHA256_SIZE];
    char text[2 * HMAC_SHA256_SIZE + 1];
    hmac_sha256(key, sizeof key, "Hi There", 8, tag);
    hex(tag, sizeof tag, text);
    assert(strcmp(text,
        "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7") == 0);

    /* RFC 4231 test case 2: key "Jefe", data "what do ya want for nothing?" */
    hmac_sha256((const uint8_t *)"Jefe", 4,
                "what do ya want for nothing?", 28, tag);
    hex(tag, sizeof tag, text);
    assert(strcmp(text,
        "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843") == 0);

    /* RFC 4231 test case 3: key 0xaa x20, data 0xdd x50. */
    uint8_t data[50];
    memset(data, 0xdd, sizeof data);
    memset(key, 0xaa, sizeof key);
    hmac_sha256(key, sizeof key, data, sizeof data, tag);
    hex(tag, sizeof tag, text);
    assert(strcmp(text,
        "773ea91e36800e46854db8ebd09181a72959098b3ef8c122d9635514ced565fe") == 0);

    /* RFC 4231 test case 6: key 131 bytes, longer than the block. */
    uint8_t long_key[131];
    memset(long_key, 0xaa, sizeof long_key);
    hmac_sha256(long_key, sizeof long_key,
                "Test Using Larger Than Block-Size Key - Hash Key First", 54, tag);
    hex(tag, sizeof tag, text);
    assert(strcmp(text,
        "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54") == 0);

    printf("PASS HMAC-SHA256 RFC 4231 vectors\n");
}

static void test_safe_equal(void)
{
    uint8_t a[32], b[32];
    memset(a, 0x5a, sizeof a);
    memcpy(b, a, sizeof b);
    assert(hmac_safe_equal(a, b, sizeof a));
    b[31] ^= 0x01;
    assert(!hmac_safe_equal(a, b, sizeof a));
    b[31] ^= 0x01;
    b[0] ^= 0x80;
    assert(!hmac_safe_equal(a, b, sizeof a));
    printf("PASS constant-time comparison detects any difference\n");
}

int main(void)
{
    test_sha256_vectors();
    test_incremental();
    test_hmac_vectors();
    test_safe_equal();
    puts("sha256 and hmac tests passed");
    return 0;
}
