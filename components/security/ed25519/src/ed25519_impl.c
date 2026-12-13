/*
 * RFC 8032 Ed25519 verification: SHA-512 (FIPS 180-4), field arithmetic
 * modulo 2^255 - 19, the twisted-Edwards group and scalar reduction mod L.
 *
 * The 256-bit field elements use the widely published radix-2^16 signed-limb
 * representation of the public-domain TweetNaCl code. Only verification is
 * implemented: there is no signing path, no secret key and no heap. All
 * file-scope objects are const; the curve constants are decoded from their
 * canonical encodings per call so the table stays verifiable bytes.
 */

#include "components/security/ed25519/include/nd_ed25519.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/services/ota_verify/ota_verify.h"

/* ---------------------------------------------------------------- SHA-512 */

static const uint64_t s_sha512_h0[8] = {
    0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL,
    0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL,
    0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL,
    0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL
};

static const uint64_t s_sha512_k[80] = {
    0x428a2f98d728ae22ULL, 0x7137449123ef65cdULL,
    0xb5c0fbcfec4d3b2fULL, 0xe9b5dba58189dbbcULL,
    0x3956c25bf348b538ULL, 0x59f111f1b605d019ULL,
    0x923f82a4af194f9bULL, 0xab1c5ed5da6d8118ULL,
    0xd807aa98a3030242ULL, 0x12835b0145706fbeULL,
    0x243185be4ee4b28cULL, 0x550c7dc3d5ffb4e2ULL,
    0x72be5d74f27b896fULL, 0x80deb1fe3b1696b1ULL,
    0x9bdc06a725c71235ULL, 0xc19bf174cf692694ULL,
    0xe49b69c19ef14ad2ULL, 0xefbe4786384f25e3ULL,
    0x0fc19dc68b8cd5b5ULL, 0x240ca1cc77ac9c65ULL,
    0x2de92c6f592b0275ULL, 0x4a7484aa6ea6e483ULL,
    0x5cb0a9dcbd41fbd4ULL, 0x76f988da831153b5ULL,
    0x983e5152ee66dfabULL, 0xa831c66d2db43210ULL,
    0xb00327c898fb213fULL, 0xbf597fc7beef0ee4ULL,
    0xc6e00bf33da88fc2ULL, 0xd5a79147930aa725ULL,
    0x06ca6351e003826fULL, 0x142929670a0e6e70ULL,
    0x27b70a8546d22ffcULL, 0x2e1b21385c26c926ULL,
    0x4d2c6dfc5ac42aedULL, 0x53380d139d95b3dfULL,
    0x650a73548baf63deULL, 0x766a0abb3c77b2a8ULL,
    0x81c2c92e47edaee6ULL, 0x92722c851482353bULL,
    0xa2bfe8a14cf10364ULL, 0xa81a664bbc423001ULL,
    0xc24b8b70d0f89791ULL, 0xc76c51a30654be30ULL,
    0xd192e819d6ef5218ULL, 0xd69906245565a910ULL,
    0xf40e35855771202aULL, 0x106aa07032bbd1b8ULL,
    0x19a4c116b8d2d0c8ULL, 0x1e376c085141ab53ULL,
    0x2748774cdf8eeb99ULL, 0x34b0bcb5e19b48a8ULL,
    0x391c0cb3c5c95a63ULL, 0x4ed8aa4ae3418acbULL,
    0x5b9cca4f7763e373ULL, 0x682e6ff3d6b2b8a3ULL,
    0x748f82ee5defb2fcULL, 0x78a5636f43172f60ULL,
    0x84c87814a1f0ab72ULL, 0x8cc702081a6439ecULL,
    0x90befffa23631e28ULL, 0xa4506cebde82bde9ULL,
    0xbef9a3f7b2c67915ULL, 0xc67178f2e372532bULL,
    0xca273eceea26619cULL, 0xd186b8c721c0c207ULL,
    0xeada7dd6cde0eb1eULL, 0xf57d4f7fee6ed178ULL,
    0x06f067aa72176fbaULL, 0x0a637dc5a2c898a6ULL,
    0x113f9804bef90daeULL, 0x1b710b35131c471bULL,
    0x28db77f523047d84ULL, 0x32caab7b40c72493ULL,
    0x3c9ebe0a15c9bebcULL, 0x431d67c49c100d4cULL,
    0x4cc5d4becb3e42b6ULL, 0x597f299cfc657e2aULL,
    0x5fcb6fab3ad6faecULL, 0x6c44198c4a475817ULL
};

static uint64_t sha512_rotr(uint64_t value, unsigned count)
{
    return (value >> count) | (value << (64u - count));
}

static void sha512_block(uint64_t state[8], const uint8_t block[128])
{
    uint64_t w[80];
    uint64_t a;
    uint64_t b;
    uint64_t c;
    uint64_t d;
    uint64_t e;
    uint64_t f;
    uint64_t g;
    uint64_t h;
    size_t i;
    size_t j;

    for (i = 0u; i < 16u; i++) {
        uint64_t word = 0u;

        for (j = 0u; j < 8u; j++) {
            word = (word << 8) | (uint64_t)block[i * 8u + j];
        }
        w[i] = word;
    }
    for (i = 16u; i < 80u; i++) {
        uint64_t s0 = sha512_rotr(w[i - 15u], 1u)
                      ^ sha512_rotr(w[i - 15u], 8u) ^ (w[i - 15u] >> 7);
        uint64_t s1 = sha512_rotr(w[i - 2u], 19u)
                      ^ sha512_rotr(w[i - 2u], 61u) ^ (w[i - 2u] >> 6);

        w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
    }

    a = state[0];
    b = state[1];
    c = state[2];
    d = state[3];
    e = state[4];
    f = state[5];
    g = state[6];
    h = state[7];
    for (i = 0u; i < 80u; i++) {
        uint64_t t1 = h + (sha512_rotr(e, 14u) ^ sha512_rotr(e, 18u)
                           ^ sha512_rotr(e, 41u))
                      + ((e & f) ^ ((~e) & g)) + s_sha512_k[i] + w[i];
        uint64_t t2 = (sha512_rotr(a, 28u) ^ sha512_rotr(a, 34u)
                       ^ sha512_rotr(a, 39u))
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

typedef struct {
    uint64_t state[8];
    uint64_t total;
    uint8_t buf[128];
    size_t fill;
} sha512_t;

static void sha512_init(sha512_t *ctx)
{
    size_t i;

    for (i = 0u; i < 8u; i++) {
        ctx->state[i] = s_sha512_h0[i];
    }
    ctx->total = 0u;
    ctx->fill = 0u;
}

static void sha512_update(sha512_t *ctx, const uint8_t *data, size_t len)
{
    size_t i;

    ctx->total += (uint64_t)len;
    for (i = 0u; i < len; i++) {
        ctx->buf[ctx->fill] = data[i];
        ctx->fill++;
        if (ctx->fill == sizeof(ctx->buf)) {
            sha512_block(ctx->state, ctx->buf);
            ctx->fill = 0u;
        }
    }
}

static void sha512_final(sha512_t *ctx, uint8_t out[64])
{
    uint64_t bits_hi = ctx->total >> 61;
    uint64_t bits_lo = ctx->total << 3;
    size_t i;
    size_t j;

    ctx->buf[ctx->fill] = 0x80u;
    ctx->fill++;
    if (ctx->fill > 112u) {
        while (ctx->fill < sizeof(ctx->buf)) {
            ctx->buf[ctx->fill] = 0u;
            ctx->fill++;
        }
        sha512_block(ctx->state, ctx->buf);
        ctx->fill = 0u;
    }
    while (ctx->fill < 112u) {
        ctx->buf[ctx->fill] = 0u;
        ctx->fill++;
    }
    for (i = 0u; i < 8u; i++) {
        ctx->buf[112u + i] = (uint8_t)(bits_hi >> (56u - 8u * i));
        ctx->buf[120u + i] = (uint8_t)(bits_lo >> (56u - 8u * i));
    }
    sha512_block(ctx->state, ctx->buf);
    for (i = 0u; i < 8u; i++) {
        for (j = 0u; j < 8u; j++) {
            out[i * 8u + j] = (uint8_t)(ctx->state[i] >> (56u - 8u * j));
        }
    }
}

static void sha512(const uint8_t *first, size_t first_len,
                   const uint8_t *second, size_t second_len,
                   const uint8_t *third, size_t third_len, uint8_t out[64])
{
    sha512_t ctx;

    sha512_init(&ctx);
    sha512_update(&ctx, first, first_len);
    sha512_update(&ctx, second, second_len);
    sha512_update(&ctx, third, third_len);
    sha512_final(&ctx, out);
}

/* --------------------------------------------------------- field mod p    */

/* p = 2^255 - 19. The canonical encodings below are the little-endian byte
 * strings a verifier reads from the wire. */
static const uint8_t s_field_p_d[32] = {
    0xa3, 0x78, 0x59, 0x13, 0xca, 0x4d, 0xeb, 0x75,
    0xab, 0xd8, 0x41, 0x41, 0x4d, 0x0a, 0x70, 0x00,
    0x98, 0xe8, 0x79, 0x77, 0x79, 0x40, 0xc7, 0x8c,
    0x73, 0xfe, 0x6f, 0x2b, 0xee, 0x6c, 0x03, 0x52
};

static const uint8_t s_field_sqrtm1[32] = {
    0xb0, 0xa0, 0x0e, 0x4a, 0x27, 0x1b, 0xee, 0xc4,
    0x78, 0xe4, 0x2f, 0xad, 0x06, 0x18, 0x43, 0x2f,
    0xa7, 0xd7, 0xfb, 0x3d, 0x99, 0x00, 0x4d, 0x2b,
    0x0b, 0xdf, 0xc1, 0x4f, 0x80, 0x24, 0x83, 0x2b
};

typedef struct {
    int64_t v[16];
} fe_t;

typedef struct {
    fe_t d;
    fe_t d2;
    fe_t sqrtm1;
} curve_t;

static void fe_zero(fe_t *out)
{
    size_t i;

    for (i = 0u; i < 16u; i++) {
        out->v[i] = 0;
    }
}

static void fe_one(fe_t *out)
{
    fe_zero(out);
    out->v[0] = 1;
}

static void fe_copy(fe_t *out, const fe_t *in)
{
    size_t i;

    for (i = 0u; i < 16u; i++) {
        out->v[i] = in->v[i];
    }
}

static void fe_add(fe_t *out, const fe_t *left, const fe_t *right)
{
    size_t i;

    for (i = 0u; i < 16u; i++) {
        out->v[i] = left->v[i] + right->v[i];
    }
}

static void fe_sub(fe_t *out, const fe_t *left, const fe_t *right)
{
    size_t i;

    for (i = 0u; i < 16u; i++) {
        out->v[i] = left->v[i] - right->v[i];
    }
}

static void fe_carry(fe_t *out)
{
    size_t i;

    for (i = 0u; i < 16u; i++) {
        int64_t carry;

        out->v[i] += (int64_t)1 << 16;
        carry = out->v[i] >> 16;
        if (i < 15u) {
            out->v[i + 1u] += carry - 1;
        } else {
            out->v[0] += 38 * (carry - 1);
        }
        out->v[i] -= carry * 65536;
    }
}

static void fe_cswap(fe_t *left, fe_t *right, int64_t swap)
{
    int64_t mask = ~(swap - 1);
    size_t i;

    for (i = 0u; i < 16u; i++) {
        int64_t diff = mask & (left->v[i] ^ right->v[i]);

        left->v[i] ^= diff;
        right->v[i] ^= diff;
    }
}

static void fe_mul(fe_t *out, const fe_t *left, const fe_t *right)
{
    int64_t product[31] = {0};
    size_t i;
    size_t j;

    for (i = 0u; i < 16u; i++) {
        for (j = 0u; j < 16u; j++) {
            product[i + j] += left->v[i] * right->v[j];
        }
    }
    for (i = 0u; i < 15u; i++) {
        product[i] += 38 * product[i + 16u];
    }
    for (i = 0u; i < 16u; i++) {
        out->v[i] = product[i];
    }
    fe_carry(out);
    fe_carry(out);
}

static void fe_sq(fe_t *out, const fe_t *value)
{
    fe_mul(out, value, value);
}

static void fe_invert(fe_t *out, const fe_t *value)
{
    fe_t work;
    int exponent;

    fe_copy(&work, value);
    for (exponent = 253; exponent >= 0; exponent--) {
        fe_sq(&work, &work);
        if (exponent != 2 && exponent != 4) {
            fe_mul(&work, &work, value);
        }
    }
    fe_copy(out, &work);
}

static void fe_pow2523(fe_t *out, const fe_t *value)
{
    fe_t work;
    int exponent;

    fe_copy(&work, value);
    for (exponent = 250; exponent >= 0; exponent--) {
        fe_sq(&work, &work);
        if (exponent != 1) {
            fe_mul(&work, &work, value);
        }
    }
    fe_copy(out, &work);
}

static void fe_unpack(fe_t *out, const uint8_t encoded[32])
{
    size_t i;

    for (i = 0u; i < 16u; i++) {
        out->v[i] = (int64_t)encoded[2u * i]
                    + ((int64_t)encoded[2u * i + 1u] << 8);
    }
    out->v[15] &= 0x7fff;
}

static void fe_pack(uint8_t out[32], const fe_t *value)
{
    fe_t work;
    fe_t reduced;
    size_t i;
    size_t pass;
    int64_t borrow;

    fe_copy(&work, value);
    fe_carry(&work);
    fe_carry(&work);
    fe_carry(&work);
    for (pass = 0u; pass < 2u; pass++) {
        reduced.v[0] = work.v[0] - 0xffed;
        for (i = 1u; i < 15u; i++) {
            reduced.v[i] = work.v[i] - 0xffff
                           - ((reduced.v[i - 1u] >> 16) & 1);
            reduced.v[i - 1u] &= 0xffff;
        }
        reduced.v[15] = work.v[15] - 0x7fff
                        - ((reduced.v[14] >> 16) & 1);
        borrow = (reduced.v[15] >> 16) & 1;
        reduced.v[14] &= 0xffff;
        fe_cswap(&work, &reduced, 1 - borrow);
    }
    for (i = 0u; i < 16u; i++) {
        out[2u * i] = (uint8_t)(work.v[i] & 0xff);
        out[2u * i + 1u] = (uint8_t)(work.v[i] >> 8);
    }
}

static int fe_equal(const fe_t *left, const fe_t *right)
{
    uint8_t a[32];
    uint8_t b[32];
    uint8_t diff = 0u;
    size_t i;

    fe_pack(a, left);
    fe_pack(b, right);
    for (i = 0u; i < 32u; i++) {
        diff |= (uint8_t)(a[i] ^ b[i]);
    }
    return diff == 0u;
}

static uint8_t fe_parity(const fe_t *value)
{
    uint8_t encoded[32];

    fe_pack(encoded, value);
    return (uint8_t)(encoded[0] & 1u);
}

/* ---------------------------------------------------- Edwards group       */

typedef struct {
    fe_t x;
    fe_t y;
    fe_t z;
    fe_t t;
} ge_t;

static void ge_identity(ge_t *point)
{
    fe_zero(&point->x);
    fe_one(&point->y);
    fe_one(&point->z);
    fe_zero(&point->t);
}

static void ge_cswap(ge_t *left, ge_t *right, int64_t swap)
{
    fe_cswap(&left->x, &right->x, swap);
    fe_cswap(&left->y, &right->y, swap);
    fe_cswap(&left->z, &right->z, swap);
    fe_cswap(&left->t, &right->t, swap);
}

/* Unified extended-coordinate addition (complete for all curve points). */
static void ge_add(ge_t *left, const ge_t *right, const fe_t *d2)
{
    fe_t a;
    fe_t b;
    fe_t c;
    fe_t d;
    fe_t e;
    fe_t f;
    fe_t g;
    fe_t h;
    fe_t tmp;

    fe_sub(&a, &left->y, &left->x);
    fe_sub(&tmp, &right->y, &right->x);
    fe_mul(&a, &a, &tmp);
    fe_add(&b, &left->x, &left->y);
    fe_add(&tmp, &right->x, &right->y);
    fe_mul(&b, &b, &tmp);
    fe_mul(&c, &left->t, &right->t);
    fe_mul(&c, &c, d2);
    fe_mul(&d, &left->z, &right->z);
    fe_add(&d, &d, &d);
    fe_sub(&e, &b, &a);
    fe_sub(&f, &d, &c);
    fe_add(&g, &d, &c);
    fe_add(&h, &b, &a);

    fe_mul(&left->x, &e, &f);
    fe_mul(&left->y, &h, &g);
    fe_mul(&left->z, &g, &f);
    fe_mul(&left->t, &e, &h);
}

static void ge_scalarmult(ge_t *out, const uint8_t scalar[32],
                          const ge_t *base, const fe_t *d2)
{
    ge_t p2;
    ge_t p3;
    int bit;

    ge_identity(&p2);
    p3 = *base;
    for (bit = 255; bit >= 0; bit--) {
        int64_t select = (int64_t)((scalar[(unsigned)bit >> 3]
                                    >> ((unsigned)bit & 7u)) & 1u);

        ge_cswap(&p2, &p3, select);
        ge_add(&p3, &p2, d2);
        ge_add(&p2, &p2, d2);
        ge_cswap(&p2, &p3, select);
    }
    *out = p2;
}

static void curve_init(curve_t *curve)
{
    fe_unpack(&curve->d, s_field_p_d);
    fe_add(&curve->d2, &curve->d, &curve->d);
    fe_unpack(&curve->sqrtm1, s_field_sqrtm1);
}

/* Decode a compressed point. With negate set the result is -A, which lets the
 * verifier evaluate [S]B + [h](-A) instead of subtracting points. Returns 0
 * on success and -1 when the encoding is not on the curve. */
static int ge_unpack(ge_t *out, const uint8_t encoded[32], int negate,
                     const curve_t *curve)
{
    fe_t num;
    fe_t den;
    fe_t den2;
    fe_t den4;
    fe_t den6;
    fe_t tmp;
    fe_t check;
    uint8_t canonical[32];
    uint8_t sign = (uint8_t)(encoded[31] >> 7);
    size_t i;

    fe_one(&out->z);
    fe_unpack(&out->y, encoded);
    fe_pack(canonical, &out->y);
    canonical[31] = (uint8_t)(canonical[31] | (encoded[31] & 0x80u));
    for (i = 0u; i < 32u; i++) {
        if (canonical[i] != encoded[i]) {
            return -1;
        }
    }
    fe_sq(&num, &out->y);
    fe_mul(&den, &num, &curve->d);
    fe_sub(&num, &num, &out->z);
    fe_add(&den, &out->z, &den);

    fe_sq(&den2, &den);
    fe_sq(&den4, &den2);
    fe_mul(&den6, &den4, &den2);
    fe_mul(&tmp, &den6, &num);
    fe_mul(&tmp, &tmp, &den);
    fe_pow2523(&tmp, &tmp);
    fe_mul(&tmp, &tmp, &num);
    fe_mul(&tmp, &tmp, &den);
    fe_mul(&tmp, &tmp, &den);
    fe_mul(&out->x, &tmp, &den);

    fe_sq(&check, &out->x);
    fe_mul(&check, &check, &den);
    if (!fe_equal(&check, &num)) {
        fe_mul(&out->x, &out->x, &curve->sqrtm1);
    }
    fe_sq(&check, &out->x);
    fe_mul(&check, &check, &den);
    if (!fe_equal(&check, &num)) {
        return -1;
    }
    {
        fe_t zero;

        fe_zero(&zero);
        if ((sign != 0u) && fe_equal(&out->x, &zero)) {
            return -1; /* RFC 8032 5.1.3: x == 0 and x_0 == 1 */
        }
    }
    if (fe_parity(&out->x) != (uint8_t)(sign ^ (uint8_t)(negate != 0))) {
        fe_t zero;

        fe_zero(&zero);
        fe_sub(&out->x, &zero, &out->x);
    }
    fe_mul(&out->t, &out->x, &out->y);
    return 0;
}

static void ge_pack(uint8_t out[32], const ge_t *point)
{
    fe_t inverse;
    fe_t x;
    fe_t y;

    fe_invert(&inverse, &point->z);
    fe_mul(&x, &point->x, &inverse);
    fe_mul(&y, &point->y, &inverse);
    fe_pack(out, &y);
    out[31] = (uint8_t)(out[31] ^ (fe_parity(&x) << 7));
}

/* ------------------------------------------------------ scalar mod L      */

/* L = 2^252 + 27742317777372353535851937790883648493, little-endian. */
static const uint8_t s_scalar_l[32] = {
    0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58,
    0xd6, 0x9c, 0xf7, 0xa2, 0xde, 0xf9, 0xde, 0x14,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10
};

/* Canonical scalar check: 1 when s < L, 0 otherwise. */
static int sc_is_canonical(const uint8_t s[32])
{
    unsigned borrow = 0u;
    size_t i;

    for (i = 0u; i < 32u; i++) {
        unsigned diff = (unsigned)s[i] - (unsigned)s_scalar_l[i] - borrow;

        borrow = (diff >> 8) & 1u;
    }
    return (int)borrow;
}

/* Reduce a 512-bit little-endian value modulo L (TweetNaCl's modL). */
static void sc_reduce(uint8_t out[64])
{
    int64_t x[64];
    int64_t carry;
    int i;
    int j;

    for (i = 0; i < 64; i++) {
        x[i] = (int64_t)out[i];
    }
    for (i = 63; i >= 32; i--) {
        carry = 0;
        for (j = i - 32; j < i - 12; j++) {
            x[j] += carry - 16 * x[i] * (int64_t)s_scalar_l[j - (i - 32)];
            carry = (x[j] + 128) >> 8;
            x[j] -= carry * 256;
        }
        x[j] += carry;
        x[i] = 0;
    }
    carry = 0;
    for (j = 0; j < 32; j++) {
        x[j] += carry - (x[31] >> 4) * (int64_t)s_scalar_l[j];
        carry = x[j] >> 8;
        x[j] &= 255;
    }
    for (j = 0; j < 32; j++) {
        x[j] -= carry * (int64_t)s_scalar_l[j];
    }
    for (i = 0; i < 32; i++) {
        x[i + 1] += x[i] >> 8;
        out[i] = (uint8_t)(x[i] & 255);
    }
    for (i = 32; i < 64; i++) {
        out[i] = 0u;
    }
}

/* ---------------------------------------------------------- verification */

static int ct_verify_32(const uint8_t *left, const uint8_t *right)
{
    uint32_t diff = 0u;
    size_t i;

    for (i = 0u; i < 32u; i++) {
        diff |= (uint32_t)(left[i] ^ right[i]);
    }
    return (int)((diff - 1u) >> 31);
}

static const uint8_t s_base_point[32] = {
    0x58, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66,
    0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66,
    0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66,
    0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66
};

int nd_ed25519_verify(const uint8_t pk[32], const uint8_t sig[64],
                      const uint8_t *msg, size_t msg_len)
{
    curve_t curve;
    ge_t negated_public;
    ge_t base;
    ge_t term;
    ge_t sum;
    uint8_t digest[64];
    uint8_t encoded[32];
    int verdict;

    if (pk == NULL || sig == NULL || (msg == NULL && msg_len != 0u)) {
        return -1;
    }
    /* RFC 8032 section 5.1.7: reject the non-canonical S + kL forms. */
    if (sc_is_canonical(&sig[32]) == 0) {
        return -1;
    }
    curve_init(&curve);
    if (ge_unpack(&negated_public, pk, 1, &curve) != 0) {
        return -1;
    }
    /* A public key in the torsion subgroup (order 1, 2, 4 or 8) makes the
     * verification equation satisfiable for arbitrary messages. [8]P is the
     * identity exactly for those keys. */
    {
        static const uint8_t cofactor[32] = { 8u };
        static const uint8_t identity[32] = { 1u };
        ge_t cofactored;

        ge_scalarmult(&cofactored, cofactor, &negated_public, &curve.d2);
        ge_pack(encoded, &cofactored);
        if (memcmp(encoded, identity, sizeof(identity)) == 0) {
            return -1;
        }
    }
    if (ge_unpack(&base, s_base_point, 0, &curve) != 0) {
        return -1;
    }
    sha512(sig, 32u, pk, 32u, msg, msg_len, digest);
    sc_reduce(digest);

    ge_identity(&sum);
    ge_scalarmult(&term, digest, &negated_public, &curve.d2);
    ge_add(&sum, &term, &curve.d2);
    ge_scalarmult(&term, &sig[32], &base, &curve.d2);
    ge_add(&sum, &term, &curve.d2);

    ge_pack(encoded, &sum);
    verdict = ct_verify_32(encoded, sig);
    return verdict == 1 ? 0 : -1;
}

int nd_ed25519_ota_verify(void *ctx,
                          const uint8_t public_key[ND_OTA_PUBLIC_KEY_LEN],
                          const uint8_t signature[ND_OTA_SIGNATURE_LEN],
                          const uint8_t *message, size_t message_len)
{
    (void)ctx;
    if (public_key == NULL || signature == NULL
        || (message == NULL && message_len != 0u)) {
        return 0;
    }
    return nd_ed25519_verify(public_key, signature, message, message_len) == 0
           ? 1 : 0;
}
