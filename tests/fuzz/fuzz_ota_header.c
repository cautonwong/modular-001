/* libFuzzer target: A/B signed-header verification. The fuzzer input is the
 * image: the first ND_OTA_SIGNED_PREFIX_LEN bytes are the signed header and
 * the rest is the payload, so header_len is always at least 112 bytes. The
 * Ed25519 check is an injected port returning 1; the header, length, rollback
 * and SHA-256 paths stay real. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/services/ota_verify/ota_verify.h"

static int accept_signature(void *ctx,
                            const uint8_t public_key[ND_OTA_PUBLIC_KEY_LEN],
                            const uint8_t signature[ND_OTA_SIGNATURE_LEN],
                            const uint8_t *message, size_t message_len)
{
    (void)ctx;
    (void)public_key;
    (void)signature;
    (void)message;
    (void)message_len;
    return 1;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    nd_ota_verify_port_t port;
    const size_t header_len = sizeof(nd_signed_hdr_t);
    uint32_t counter;

    if (size < header_len) {
        return 0;
    }
    port.verify = accept_signature;
    port.ctx = NULL;
    port.public_key = data;

    (void)nd_ota_verify_image(&port, data, size, data + header_len,
                              size - header_len, 0u);

    /* The same split with a counter above the stored one exercises the
     * rollback gate. */
    counter = (uint32_t)data[8] | ((uint32_t)data[9] << 8)
              | ((uint32_t)data[10] << 16) | ((uint32_t)data[11] << 24);
    (void)nd_ota_verify_image(&port, data, size, data + header_len,
                              size - header_len, counter + 1u);
    return 0;
}
