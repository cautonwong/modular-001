/*
 * Bounded proof for the OTA signed-header verifier.
 *
 * `header` is exactly one nd_signed_hdr_t object and the payload buffer is
 * PAYLOAD_BOUND bytes with a symbolic length inside that bound. CBMC checks
 * that every read stays inside the two objects on both the accepted and the
 * rejected paths, and that the verifier returns a contract code. The injected
 * port reads the 48-byte signed prefix without leaving it, so the proof covers
 * the message hand-off as well.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/services/ota_verify/ota_verify.h"

#define PAYLOAD_BOUND 16u

static int accept_signature(void *ctx,
                            const uint8_t public_key[ND_OTA_PUBLIC_KEY_LEN],
                            const uint8_t signature[ND_OTA_SIGNATURE_LEN],
                            const uint8_t *message, size_t message_len)
{
    uint8_t seen = 0;
    size_t i;

    (void)ctx;
    (void)public_key;
    (void)signature;
    __CPROVER_assert(message_len == ND_OTA_SIGNED_PREFIX_LEN,
                     "the port sees the signed prefix length");
    for (i = 0; i < message_len; i++) {
        seen ^= message[i];
    }
    (void)seen;
    return 1;
}

int main(void)
{
    uint8_t header[sizeof(nd_signed_hdr_t)];
    uint8_t payload[PAYLOAD_BOUND];
    uint8_t public_key[ND_OTA_PUBLIC_KEY_LEN];
    nd_ota_verify_port_t port;
    size_t payload_len;
    uint32_t current_counter;
    nd_ota_verify_result_t result;
    nd_signed_hdr_t seen;

    __CPROVER_assume(payload_len <= PAYLOAD_BOUND);
    port.verify = accept_signature;
    port.ctx = NULL;
    port.public_key = public_key;
    result = nd_ota_verify_image(&port, header, sizeof(header), payload,
                                 payload_len, current_counter);
    __CPROVER_assert(result >= ND_OTA_VERIFY_SIGNATURE
                         && result <= ND_OTA_VERIFY_OK,
                     "the verifier returns a contract code");
    memcpy(&seen, header, sizeof(seen));
    if (seen.magic != ND_OTA_HDR_MAGIC) {
        __CPROVER_assert(result == ND_OTA_VERIFY_HEADER,
                         "a wrong magic is rejected");
    }
    if (seen.format_ver != ND_OTA_FORMAT_VERSION) {
        __CPROVER_assert(result == ND_OTA_VERIFY_HEADER,
                         "a wrong format version is rejected");
    }
    if (seen.anti_rollback_counter < current_counter
        && seen.magic == ND_OTA_HDR_MAGIC
        && seen.format_ver == ND_OTA_FORMAT_VERSION) {
        __CPROVER_assert(result == ND_OTA_VERIFY_ROLLBACK,
                         "a rollback counter is rejected");
    }
    if (seen.payload_len != (uint32_t)payload_len
        && seen.magic == ND_OTA_HDR_MAGIC
        && seen.format_ver == ND_OTA_FORMAT_VERSION
        && seen.anti_rollback_counter >= current_counter) {
        __CPROVER_assert(result == ND_OTA_VERIFY_LENGTH,
                         "a payload length mismatch is rejected");
    }
    return 0;
}
