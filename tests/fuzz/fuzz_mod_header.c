/* libFuzzer target: signed module header + metadata gate.
 *
 * The OTA envelope is real (length, rollback, SHA-256 and injected Ed25519
 * port); the metadata gate is called directly with the first 20 input bytes so
 * ABI major/minor, slot capacity and Capability ACL rejection are reached even
 * when the random digest does not match. No crash, leak or UB is expected. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/mod_abi/nd_mod_header.h"

static uint32_t load_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16)
           | ((uint32_t)p[3] << 24);
}

static int fake_signature(void *ctx,
                          const uint8_t key[ND_OTA_PUBLIC_KEY_LEN],
                          const uint8_t signature[ND_OTA_SIGNATURE_LEN],
                          const uint8_t *message, size_t message_len)
{
    (void)ctx;
    (void)key;
    (void)message;
    (void)message_len;
    return signature[0] & 1u;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    nd_mod_meta_t meta;
    nd_mod_slot_limits_t limits;
    nd_ota_verify_port_t port;
    uint32_t granted;

    if (size < sizeof(meta)) {
        return 0;
    }
    memcpy(&meta, data, sizeof(meta));
    limits.flash_bytes = load_u32(data + 4);
    limits.ram_bytes = load_u32(data + 8);
    granted = load_u32(data + 12);
    (void)nd_mod_check_meta(&meta, &limits, (uint16_t)load_u32(data),
                            (uint16_t)load_u32(data + 4), granted);

    if (size >= sizeof(nd_mod_hdr_t)) {
        port.verify = fake_signature;
        port.ctx = NULL;
        port.public_key = data;
        (void)nd_mod_verify_image(&port, data, size, load_u32(data + 8),
                                  &limits, (uint16_t)load_u32(data),
                                  (uint16_t)load_u32(data + 4), granted);
    }
    return 0;
}
