#include "unity.h"

#include <string.h>

#include "components/security/ed25519/include/nd_ed25519.h"
#include "components/services/ota_verify/ota_verify.h"

/* RFC 8032-shaped Ed25519 vector generated with OpenSSL 3.0 over the exact
 * 48-byte signed prefix below. The injected port in this test recognises the
 * recorded vector; the bootloader supplies the real verifier. */
static const uint8_t vector_public_key[ND_OTA_PUBLIC_KEY_LEN] = {
    0x42, 0x56, 0x12, 0x0f, 0x9f, 0xb0, 0x18, 0xbc,
    0x87, 0x57, 0x04, 0x20, 0x14, 0x4d, 0x04, 0x0c,
    0x1b, 0xa2, 0x3f, 0xdd, 0xc5, 0xd6, 0x4e, 0xfe,
    0x1f, 0x6f, 0xea, 0x76, 0x84, 0xf0, 0x7b, 0x33
};

static const uint8_t vector_signature[ND_OTA_SIGNATURE_LEN] = {
    0x0c, 0x6e, 0x16, 0xa0, 0x39, 0x61, 0x26, 0x2f,
    0xe1, 0x5f, 0xd2, 0x5e, 0xff, 0x81, 0x62, 0xc7,
    0x13, 0x20, 0x6c, 0x7c, 0x51, 0xec, 0x49, 0x8a,
    0x22, 0xf5, 0xe1, 0xe5, 0x62, 0x2d, 0x61, 0xb3,
    0x9c, 0x13, 0xba, 0x8d, 0xfd, 0x04, 0x29, 0x97,
    0xb7, 0x35, 0xf6, 0x8a, 0xc6, 0x84, 0xde, 0xb7,
    0x7f, 0x69, 0xcb, 0x5c, 0x15, 0x68, 0xca, 0x8b,
    0xc5, 0x95, 0xdd, 0x89, 0x2b, 0x1f, 0x99, 0x01
};

static const uint8_t vector_digest[ND_OTA_SHA256_LEN] = {
    0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea,
    0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
    0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c,
    0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad
};

static const uint8_t vector_prefix[ND_OTA_SIGNED_PREFIX_LEN] = {
    0x4f, 0x54, 0x41, 0x31, 0x01, 0x00, 0x00, 0x00,
    0x07, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00,
    0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea,
    0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
    0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c,
    0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad
};

static const uint8_t payload_abc[3] = { 'a', 'b', 'c' };
static int vector_calls;

static int vector_verify(void *ctx,
                         const uint8_t public_key[ND_OTA_PUBLIC_KEY_LEN],
                         const uint8_t signature[ND_OTA_SIGNATURE_LEN],
                         const uint8_t *message, size_t message_len)
{
    (void)ctx;
    vector_calls++;
    if (message_len != ND_OTA_SIGNED_PREFIX_LEN) {
        return 0;
    }
    return (memcmp(public_key, vector_public_key, ND_OTA_PUBLIC_KEY_LEN) == 0)
           && (memcmp(signature, vector_signature, ND_OTA_SIGNATURE_LEN) == 0)
           && (memcmp(message, vector_prefix, ND_OTA_SIGNED_PREFIX_LEN) == 0);
}

static nd_signed_hdr_t good_header(void)
{
    nd_signed_hdr_t hdr;

    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = ND_OTA_HDR_MAGIC;
    hdr.format_ver = ND_OTA_FORMAT_VERSION;
    hdr.anti_rollback_counter = 7;
    hdr.payload_len = sizeof(payload_abc);
    memcpy(hdr.payload_sha256, vector_digest, sizeof(vector_digest));
    memcpy(hdr.ed25519_sig, vector_signature, sizeof(vector_signature));
    return hdr;
}

static nd_ota_verify_port_t good_port(void)
{
    nd_ota_verify_port_t port;

    port.verify = vector_verify;
    port.ctx = NULL;
    port.public_key = vector_public_key;
    return port;
}

void setUp(void)
{
    vector_calls = 0;
}

void tearDown(void)
{
}

static void test_accepts_the_signed_vector(void)
{
    nd_signed_hdr_t hdr = good_header();
    nd_ota_verify_port_t port = good_port();

    TEST_ASSERT_EQUAL_UINT32(112u, sizeof(nd_signed_hdr_t));
    TEST_ASSERT_EQUAL_INT(
        ND_OTA_VERIFY_OK,
        nd_ota_verify_image(&port, (const uint8_t *)&hdr, sizeof(hdr),
                            payload_abc, sizeof(payload_abc), 7));
    TEST_ASSERT_EQUAL_INT(1, vector_calls);
}

static void test_rejects_a_tampered_signature(void)
{
    nd_signed_hdr_t hdr = good_header();
    nd_ota_verify_port_t port = good_port();

    hdr.ed25519_sig[0] ^= 0xFFu;
    TEST_ASSERT_EQUAL_INT(
        ND_OTA_VERIFY_SIGNATURE,
        nd_ota_verify_image(&port, (const uint8_t *)&hdr, sizeof(hdr),
                            payload_abc, sizeof(payload_abc), 7));
    TEST_ASSERT_EQUAL_INT(1, vector_calls);
}

static void test_rejects_a_wrong_public_key(void)
{
    nd_signed_hdr_t hdr = good_header();
    nd_ota_verify_port_t port = good_port();
    uint8_t other_key[ND_OTA_PUBLIC_KEY_LEN];

    memset(other_key, 0x5A, sizeof(other_key));
    port.public_key = other_key;
    TEST_ASSERT_EQUAL_INT(
        ND_OTA_VERIFY_SIGNATURE,
        nd_ota_verify_image(&port, (const uint8_t *)&hdr, sizeof(hdr),
                            payload_abc, sizeof(payload_abc), 7));
    TEST_ASSERT_EQUAL_INT(1, vector_calls);
}

static void test_rejects_a_tampered_payload_without_calling_the_port(void)
{
    static const uint8_t payload_abd[3] = { 'a', 'b', 'd' };
    nd_signed_hdr_t hdr = good_header();
    nd_ota_verify_port_t port = good_port();

    TEST_ASSERT_EQUAL_INT(
        ND_OTA_VERIFY_DIGEST,
        nd_ota_verify_image(&port, (const uint8_t *)&hdr, sizeof(hdr),
                            payload_abd, sizeof(payload_abd), 7));
    TEST_ASSERT_EQUAL_INT(0, vector_calls);
}

static void test_rejects_a_rollback_counter(void)
{
    nd_signed_hdr_t hdr = good_header();
    nd_ota_verify_port_t port = good_port();

    TEST_ASSERT_EQUAL_INT(
        ND_OTA_VERIFY_ROLLBACK,
        nd_ota_verify_image(&port, (const uint8_t *)&hdr, sizeof(hdr),
                            payload_abc, sizeof(payload_abc), 8));
    TEST_ASSERT_EQUAL_INT(0, vector_calls);
}

static void test_rejects_a_short_header(void)
{
    nd_signed_hdr_t hdr = good_header();
    nd_ota_verify_port_t port = good_port();

    TEST_ASSERT_EQUAL_INT(
        ND_OTA_VERIFY_HEADER,
        nd_ota_verify_image(&port, (const uint8_t *)&hdr, sizeof(hdr) - 1u,
                            payload_abc, sizeof(payload_abc), 7));
    TEST_ASSERT_EQUAL_INT(0, vector_calls);
}

static void test_rejects_a_bad_magic(void)
{
    nd_signed_hdr_t hdr = good_header();
    nd_ota_verify_port_t port = good_port();

    hdr.magic ^= 1u;
    TEST_ASSERT_EQUAL_INT(
        ND_OTA_VERIFY_HEADER,
        nd_ota_verify_image(&port, (const uint8_t *)&hdr, sizeof(hdr),
                            payload_abc, sizeof(payload_abc), 7));
}

static void test_rejects_an_unsupported_format_version(void)
{
    nd_signed_hdr_t hdr = good_header();
    nd_ota_verify_port_t port = good_port();

    hdr.format_ver = ND_OTA_FORMAT_VERSION + 1u;
    TEST_ASSERT_EQUAL_INT(
        ND_OTA_VERIFY_HEADER,
        nd_ota_verify_image(&port, (const uint8_t *)&hdr, sizeof(hdr),
                            payload_abc, sizeof(payload_abc), 7));
}

static void test_rejects_a_payload_length_mismatch(void)
{
    nd_signed_hdr_t hdr = good_header();
    nd_ota_verify_port_t port = good_port();

    TEST_ASSERT_EQUAL_INT(
        ND_OTA_VERIFY_LENGTH,
        nd_ota_verify_image(&port, (const uint8_t *)&hdr, sizeof(hdr),
                            payload_abc, sizeof(payload_abc) - 1u, 7));
    TEST_ASSERT_EQUAL_INT(0, vector_calls);
}

static void test_rejects_a_missing_verify_port(void)
{
    nd_signed_hdr_t hdr = good_header();
    nd_ota_verify_port_t port = good_port();

    port.verify = NULL;
    TEST_ASSERT_EQUAL_INT(
        ND_OTA_VERIFY_HEADER,
        nd_ota_verify_image(&port, (const uint8_t *)&hdr, sizeof(hdr),
                            payload_abc, sizeof(payload_abc), 7));

    port = good_port();
    port.public_key = NULL;
    TEST_ASSERT_EQUAL_INT(
        ND_OTA_VERIFY_HEADER,
        nd_ota_verify_image(&port, (const uint8_t *)&hdr, sizeof(hdr),
                            payload_abc, sizeof(payload_abc), 7));
}

static void test_rejects_a_small_order_key_through_the_real_verifier(void)
{
    nd_signed_hdr_t hdr = good_header();
    static const uint8_t identity_key[ND_OTA_PUBLIC_KEY_LEN] = { 1 };
    nd_ota_verify_port_t port = good_port();

    port.public_key = identity_key;
    port.verify = nd_ed25519_ota_verify;
    memset(hdr.ed25519_sig, 0, sizeof(hdr.ed25519_sig));
    hdr.ed25519_sig[0] = 1; /* R = identity, S = 0 */
    TEST_ASSERT_EQUAL_INT(
        ND_OTA_VERIFY_SIGNATURE,
        nd_ota_verify_image(&port, (const uint8_t *)&hdr, sizeof(hdr),
                            payload_abc, sizeof(payload_abc), 7));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_accepts_the_signed_vector);
    RUN_TEST(test_rejects_a_tampered_signature);
    RUN_TEST(test_rejects_a_wrong_public_key);
    RUN_TEST(test_rejects_a_tampered_payload_without_calling_the_port);
    RUN_TEST(test_rejects_a_rollback_counter);
    RUN_TEST(test_rejects_a_short_header);
    RUN_TEST(test_rejects_a_bad_magic);
    RUN_TEST(test_rejects_an_unsupported_format_version);
    RUN_TEST(test_rejects_a_payload_length_mismatch);
    RUN_TEST(test_rejects_a_missing_verify_port);
    RUN_TEST(test_rejects_a_small_order_key_through_the_real_verifier);
    return UNITY_END();
}
