#include "components/services/ota_verify/ota_verify.h"

#include <string.h>

/* SHA-256 (FIPS 180-4). The only other implementation in the tree is the
 * vendor NetX crypto stack under infra/, which a services component may not
 * include and which needs the ThreadX runtime. */

#define ND_OTA_SHA_ROUNDS 64u

static const uint32_t sha_k[ND_OTA_SHA_ROUNDS] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
    0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
    0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
    0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
    0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
    0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
    0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
    0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static uint32_t rotr(uint32_t value, unsigned count)
{
    return (value >> count) | (value << (32u - count));
}

static void sha_block(uint32_t state[8], const uint8_t block[64])
{
    uint32_t w[ND_OTA_SHA_ROUNDS];
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint32_t d;
    uint32_t e;
    uint32_t f;
    uint32_t g;
    uint32_t h;
    uint32_t t1;
    uint32_t t2;
    unsigned i;

    for (i = 0; i < 16u; i++) {
        w[i] = ((uint32_t)block[i * 4u] << 24)
               | ((uint32_t)block[i * 4u + 1u] << 16)
               | ((uint32_t)block[i * 4u + 2u] << 8)
               | (uint32_t)block[i * 4u + 3u];
    }
    for (i = 16u; i < ND_OTA_SHA_ROUNDS; i++) {
        w[i] = w[i - 16u]
               + (rotr(w[i - 15u], 7u) ^ rotr(w[i - 15u], 18u)
                  ^ (w[i - 15u] >> 3))
               + w[i - 7u]
               + (rotr(w[i - 2u], 17u) ^ rotr(w[i - 2u], 19u)
                  ^ (w[i - 2u] >> 10));
    }

    a = state[0];
    b = state[1];
    c = state[2];
    d = state[3];
    e = state[4];
    f = state[5];
    g = state[6];
    h = state[7];
    for (i = 0; i < ND_OTA_SHA_ROUNDS; i++) {
        t1 = h + (rotr(e, 6u) ^ rotr(e, 11u) ^ rotr(e, 25u))
             + ((e & f) ^ (~e & g)) + sha_k[i] + w[i];
        t2 = (rotr(a, 2u) ^ rotr(a, 13u) ^ rotr(a, 22u))
             + ((a & b) ^ (a & c) ^ (b & c));
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
    state[5] += f;
    state[6] += g;
    state[7] += h;
}

static void sha256(const uint8_t *data, size_t len, uint8_t out[32])
{
    uint32_t state[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    uint8_t block[64];
    uint64_t bits = (uint64_t)len * 8u;
    size_t fill = 0;
    size_t i;

    for (i = 0; i < len; i++) {
        block[fill] = data[i];
        fill++;
        if (fill == sizeof(block)) {
            sha_block(state, block);
            fill = 0;
        }
    }
    block[fill] = 0x80u;
    fill++;
    if (fill > 56u) {
        while (fill < sizeof(block)) {
            block[fill] = 0u;
            fill++;
        }
        sha_block(state, block);
        fill = 0;
    }
    while (fill < 56u) {
        block[fill] = 0u;
        fill++;
    }
    for (i = 0; i < 8u; i++) {
        block[56u + i] = (uint8_t)(bits >> (56u - 8u * (unsigned)i));
    }
    sha_block(state, block);
    for (i = 0; i < 8u; i++) {
        out[i * 4u] = (uint8_t)((state[i] >> 24) & 0xFFu);
        out[i * 4u + 1u] = (uint8_t)((state[i] >> 16) & 0xFFu);
        out[i * 4u + 2u] = (uint8_t)((state[i] >> 8) & 0xFFu);
        out[i * 4u + 3u] = (uint8_t)(state[i] & 0xFFu);
    }
}

static void put_le32(uint8_t *out, uint32_t value)
{
    out[0] = (uint8_t)(value & 0xFFu);
    out[1] = (uint8_t)((value >> 8) & 0xFFu);
    out[2] = (uint8_t)((value >> 16) & 0xFFu);
    out[3] = (uint8_t)((value >> 24) & 0xFFu);
}

nd_ota_verify_result_t nd_ota_verify_image(const nd_ota_verify_port_t *port,
                                           const uint8_t *header,
                                           size_t header_len,
                                           const uint8_t *payload,
                                           size_t payload_len,
                                           uint32_t current_counter)
{
    nd_signed_hdr_t hdr;
    uint8_t prefix[ND_OTA_SIGNED_PREFIX_LEN];
    uint8_t digest[ND_OTA_SHA256_LEN];

    if ((port == NULL) || (port->verify == NULL) || (port->public_key == NULL)
        || (header == NULL) || (header_len < sizeof(hdr))
        || ((payload == NULL) && (payload_len != 0u))) {
        return ND_OTA_VERIFY_HEADER;
    }
    memcpy(&hdr, header, sizeof(hdr));
    if (hdr.magic != ND_OTA_HDR_MAGIC) {
        return ND_OTA_VERIFY_HEADER;
    }
    if (hdr.format_ver != ND_OTA_FORMAT_VERSION) {
        return ND_OTA_VERIFY_HEADER;
    }
    if (hdr.anti_rollback_counter < current_counter) {
        return ND_OTA_VERIFY_ROLLBACK;
    }
#if SIZE_MAX > UINT32_MAX
    if (payload_len > UINT32_MAX) {
        return ND_OTA_VERIFY_LENGTH;
    }
#endif
    if (hdr.payload_len != (uint32_t)payload_len) {
        return ND_OTA_VERIFY_LENGTH;
    }
#if SIZE_MAX <= UINT32_MAX
    /* On the 32-bit targets the slot offset plus payload length must not wrap
     * size_t; on wider hosts a uint32 length cannot overflow. */
    if (hdr.payload_len > (uint32_t)(SIZE_MAX - sizeof(hdr))) {
        return ND_OTA_VERIFY_LENGTH;
    }
#endif
    put_le32(prefix, hdr.magic);
    put_le32(prefix + 4, hdr.format_ver);
    put_le32(prefix + 8, hdr.anti_rollback_counter);
    put_le32(prefix + 12, hdr.payload_len);
    memcpy(prefix + 16, hdr.payload_sha256, ND_OTA_SHA256_LEN);
    sha256(payload, payload_len, digest);
    if (memcmp(digest, hdr.payload_sha256, sizeof(digest)) != 0) {
        return ND_OTA_VERIFY_DIGEST;
    }
    if (port->verify(port->ctx, port->public_key, hdr.ed25519_sig, prefix,
                     sizeof(prefix)) != 1) {
        return ND_OTA_VERIFY_SIGNATURE;
    }
    return ND_OTA_VERIFY_OK;
}
