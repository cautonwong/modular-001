#include "support/ai_model_fixture.h"

#include "components/security/ed25519/include/nd_ed25519.h"

static const uint8_t test_public_key[ND_OTA_PUBLIC_KEY_LEN] = {
    0xb1, 0x26, 0x49, 0x8b, 0xed, 0x61, 0x7e, 0x39,
    0xb7, 0x01, 0x50, 0x25, 0xa3, 0x9f, 0x79, 0xf8,
    0x6b, 0x50, 0xff, 0x22, 0x9a, 0x1d, 0x38, 0x9a,
    0xfc, 0x8a, 0x61, 0x3a, 0x1c, 0x4f, 0x87, 0xf2
};

static const uint8_t test_schema[32] = {
    0x96, 0x09, 0x25, 0x08, 0xac, 0x30, 0xab, 0x1a,
    0xff, 0x20, 0x65, 0xda, 0xfd, 0x9b, 0xa9, 0x0d,
    0xf5, 0xe1, 0x04, 0x85, 0x0b, 0x05, 0xd2, 0x3a,
    0x11, 0xa5, 0xfd, 0x2d, 0xc5, 0x0b, 0xfb, 0xea
};

size_t ai_test_model_size(void)
{
    return (size_t)arc_diag_model_bytes;
}

const uint8_t *ai_test_expected_schema(void)
{
    return test_schema;
}

const uint8_t *ai_test_public_key(void)
{
    return test_public_key;
}

int ai_test_verify_reject(void *ctx,
                          const uint8_t public_key[ND_OTA_PUBLIC_KEY_LEN],
                          const uint8_t signature[ND_OTA_SIGNATURE_LEN],
                          const uint8_t *message, size_t message_len)
{
    (void)ctx;
    (void)public_key;
    (void)signature;
    (void)message;
    (void)message_len;
    return 0;
}

static int vector_verify(void *ctx,
                         const uint8_t public_key[ND_OTA_PUBLIC_KEY_LEN],
                         const uint8_t signature[ND_OTA_SIGNATURE_LEN],
                         const uint8_t *message, size_t message_len)
{
    (void)ctx;
    return nd_ed25519_verify(public_key, signature, message, message_len) == 0
           ? 1 : 0;
}

nd_ota_verify_port_t ai_test_verify_port(void)
{
    nd_ota_verify_port_t port;

    port.verify = vector_verify;
    port.ctx = NULL;
    port.public_key = test_public_key;
    return port;
}
