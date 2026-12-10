#include "unity.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/security/ed25519/include/nd_ed25519.h"

/* RFC 8032 section 7.1 test vectors 1, 2 and 3. The secret keys are not
 * needed for verification and are intentionally absent. */
static const uint8_t k_vector1_pk[32] = {
    0xd7, 0x5a, 0x98, 0x01, 0x82, 0xb1, 0x0a, 0xb7,
    0xd5, 0x4b, 0xfe, 0xd3, 0xc9, 0x64, 0x07, 0x3a,
    0x0e, 0xe1, 0x72, 0xf3, 0xda, 0xa6, 0x23, 0x25,
    0xaf, 0x02, 0x1a, 0x68, 0xf7, 0x07, 0x51, 0x1a
};

static const uint8_t k_vector1_sig[64] = {
    0xe5, 0x56, 0x43, 0x00, 0xc3, 0x60, 0xac, 0x72,
    0x90, 0x86, 0xe2, 0xcc, 0x80, 0x6e, 0x82, 0x8a,
    0x84, 0x87, 0x7f, 0x1e, 0xb8, 0xe5, 0xd9, 0x74,
    0xd8, 0x73, 0xe0, 0x65, 0x22, 0x49, 0x01, 0x55,
    0x5f, 0xb8, 0x82, 0x15, 0x90, 0xa3, 0x3b, 0xac,
    0xc6, 0x1e, 0x39, 0x70, 0x1c, 0xf9, 0xb4, 0x6b,
    0xd2, 0x5b, 0xf5, 0xf0, 0x59, 0x5b, 0xbe, 0x24,
    0x65, 0x51, 0x41, 0x43, 0x8e, 0x7a, 0x10, 0x0b
};

static const uint8_t k_vector2_pk[32] = {
    0x3d, 0x40, 0x17, 0xc3, 0xe8, 0x43, 0x89, 0x5a,
    0x92, 0xb7, 0x0a, 0xa7, 0x4d, 0x1b, 0x7e, 0xbc,
    0x9c, 0x98, 0x2c, 0xcf, 0x2e, 0xc4, 0x96, 0x8c,
    0xc0, 0xcd, 0x55, 0xf1, 0x2a, 0xf4, 0x66, 0x0c
};

static const uint8_t k_vector2_msg[1] = {0x72};

static const uint8_t k_vector2_sig[64] = {
    0x92, 0xa0, 0x09, 0xa9, 0xf0, 0xd4, 0xca, 0xb8,
    0x72, 0x0e, 0x82, 0x0b, 0x5f, 0x64, 0x25, 0x40,
    0xa2, 0xb2, 0x7b, 0x54, 0x16, 0x50, 0x3f, 0x8f,
    0xb3, 0x76, 0x22, 0x23, 0xeb, 0xdb, 0x69, 0xda,
    0x08, 0x5a, 0xc1, 0xe4, 0x3e, 0x15, 0x99, 0x6e,
    0x45, 0x8f, 0x36, 0x13, 0xd0, 0xf1, 0x1d, 0x8c,
    0x38, 0x7b, 0x2e, 0xae, 0xb4, 0x30, 0x2a, 0xee,
    0xb0, 0x0d, 0x29, 0x16, 0x12, 0xbb, 0x0c, 0x00
};

static const uint8_t k_vector3_pk[32] = {
    0xfc, 0x51, 0xcd, 0x8e, 0x62, 0x18, 0xa1, 0xa3,
    0x8d, 0xa4, 0x7e, 0xd0, 0x02, 0x30, 0xf0, 0x58,
    0x08, 0x16, 0xed, 0x13, 0xba, 0x33, 0x03, 0xac,
    0x5d, 0xeb, 0x91, 0x15, 0x48, 0x90, 0x80, 0x25
};

static const uint8_t k_vector3_msg[2] = {0xaf, 0x82};

static const uint8_t k_vector3_sig[64] = {
    0x62, 0x91, 0xd6, 0x57, 0xde, 0xec, 0x24, 0x02,
    0x48, 0x27, 0xe6, 0x9c, 0x3a, 0xbe, 0x01, 0xa3,
    0x0c, 0xe5, 0x48, 0xa2, 0x84, 0x74, 0x3a, 0x44,
    0x5e, 0x36, 0x80, 0xd7, 0xdb, 0x5a, 0xc3, 0xac,
    0x18, 0xff, 0x9b, 0x53, 0x8d, 0x16, 0xf2, 0x90,
    0xae, 0x67, 0xf7, 0x60, 0x98, 0x4d, 0xc6, 0x59,
    0x4a, 0x7c, 0x15, 0xe9, 0x71, 0x6e, 0xd2, 0x8d,
    0xc0, 0x27, 0xbe, 0xce, 0xea, 0x1e, 0xc4, 0x0a
};

static const uint8_t k_scalar_l[32] = {
    0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58,
    0xd6, 0x9c, 0xf7, 0xa2, 0xde, 0xf9, 0xde, 0x14,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10
};

static void add_scalar_l(uint8_t scalar[32])
{
    unsigned carry = 0u;
    size_t i;

    for (i = 0u; i < 32u; i++) {
        unsigned sum = (unsigned)scalar[i] + (unsigned)k_scalar_l[i] + carry;

        scalar[i] = (uint8_t)(sum & 0xffu);
        carry = sum >> 8;
    }
}

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_rfc8032_vector1(void)
{
    TEST_ASSERT_EQUAL_INT(0, nd_ed25519_verify(k_vector1_pk, k_vector1_sig,
                                               NULL, 0u));
}

static void test_rfc8032_vector2(void)
{
    TEST_ASSERT_EQUAL_INT(0, nd_ed25519_verify(k_vector2_pk, k_vector2_sig,
                                               k_vector2_msg,
                                               sizeof(k_vector2_msg)));
}

static void test_rfc8032_vector3(void)
{
    TEST_ASSERT_EQUAL_INT(0, nd_ed25519_verify(k_vector3_pk, k_vector3_sig,
                                               k_vector3_msg,
                                               sizeof(k_vector3_msg)));
}

static void test_signature_bit_flip_fails(void)
{
    uint8_t sig[64];
    size_t i;

    memcpy(sig, k_vector2_sig, sizeof(sig));
    for (i = 0u; i < sizeof(sig); i += 7u) {
        sig[i] ^= 0x01u;
        TEST_ASSERT_EQUAL_INT(-1, nd_ed25519_verify(k_vector2_pk, sig,
                                                    k_vector2_msg,
                                                    sizeof(k_vector2_msg)));
        sig[i] ^= 0x01u;
    }
}

static void test_message_bit_flip_fails(void)
{
    uint8_t msg[2] = {0xaf, 0x82};

    msg[1] ^= 0x01u;
    TEST_ASSERT_EQUAL_INT(-1, nd_ed25519_verify(k_vector3_pk, k_vector3_sig,
                                                msg, sizeof(msg)));
}

static void test_public_key_bit_flip_fails(void)
{
    uint8_t pk[32];

    memcpy(pk, k_vector2_pk, sizeof(pk));
    pk[7] ^= 0x01u;
    TEST_ASSERT_EQUAL_INT(-1, nd_ed25519_verify(pk, k_vector2_sig,
                                                k_vector2_msg,
                                                sizeof(k_vector2_msg)));
}

static void test_non_canonical_s_is_rejected(void)
{
    uint8_t sig[64];

    memcpy(sig, k_vector1_sig, sizeof(sig));
    add_scalar_l(&sig[32]);
    TEST_ASSERT_EQUAL_INT(-1, nd_ed25519_verify(k_vector1_pk, sig, NULL, 0u));
}

static void test_s_equal_l_is_rejected(void)
{
    uint8_t sig[64];

    memcpy(sig, k_vector1_sig, sizeof(sig));
    memset(&sig[32], 0, 32u);
    memcpy(&sig[32], k_scalar_l, sizeof(k_scalar_l));
    TEST_ASSERT_EQUAL_INT(-1, nd_ed25519_verify(k_vector1_pk, sig, NULL, 0u));
}

static void test_public_key_not_on_curve_fails(void)
{
    uint8_t pk[32];

    memset(pk, 0xff, sizeof(pk));
    TEST_ASSERT_EQUAL_INT(-1, nd_ed25519_verify(pk, k_vector2_sig,
                                                k_vector2_msg,
                                                sizeof(k_vector2_msg)));
}

static void test_ota_adapter_matches(void)
{
    uint8_t sig[64];

    TEST_ASSERT_EQUAL_INT(1, nd_ed25519_ota_verify(NULL, k_vector2_pk,
                                                   k_vector2_sig,
                                                   k_vector2_msg,
                                                   sizeof(k_vector2_msg)));
    memcpy(sig, k_vector2_sig, sizeof(sig));
    sig[0] ^= 0x80u;
    TEST_ASSERT_EQUAL_INT(0, nd_ed25519_ota_verify(NULL, k_vector2_pk, sig,
                                                   k_vector2_msg,
                                                   sizeof(k_vector2_msg)));
}

static void test_non_canonical_public_key_sign_bit_is_rejected(void)
{
    uint8_t pk[32] = { 0 };
    uint8_t sig[64] = { 0 };
    uint8_t msg[1] = { 0x07 };

    pk[0] = 1;      /* y = 1, x = 0 */
    pk[31] = 0x80;  /* x_0 = 1 is not a canonical encoding (RFC 8032 5.1.3) */
    sig[0] = 1;     /* R = identity, S = 0: the forgery shape */
    TEST_ASSERT_EQUAL_INT(-1, nd_ed25519_verify(pk, sig, msg, sizeof(msg)));
}

static void test_identity_public_key_is_rejected(void)
{
    uint8_t pk[32] = { 0 };
    uint8_t sig[64] = { 0 };
    uint8_t msg[1] = { 0x07 };

    pk[0] = 1;      /* the identity point has order 1 */
    sig[0] = 1;     /* R = identity, S = 0 */
    TEST_ASSERT_EQUAL_INT(-1, nd_ed25519_verify(pk, sig, msg, sizeof(msg)));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_rfc8032_vector1);
    RUN_TEST(test_rfc8032_vector2);
    RUN_TEST(test_rfc8032_vector3);
    RUN_TEST(test_signature_bit_flip_fails);
    RUN_TEST(test_message_bit_flip_fails);
    RUN_TEST(test_public_key_bit_flip_fails);
    RUN_TEST(test_non_canonical_s_is_rejected);
    RUN_TEST(test_s_equal_l_is_rejected);
    RUN_TEST(test_public_key_not_on_curve_fails);
    RUN_TEST(test_ota_adapter_matches);
    RUN_TEST(test_non_canonical_public_key_sign_bit_is_rejected);
    RUN_TEST(test_identity_public_key_is_rejected);
    return UNITY_END();
}
