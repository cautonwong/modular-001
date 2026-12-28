/* libFuzzer target: DLMS security envelope framing, AES-GCM port calls and
 * the unicast replay window. The injected cipher is deterministic and bounded
 * by the caller output capacity checked by the production code. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/protocol/dlms/include/nd_dlms_security.h"

static int fake_encrypt(void *ctx, const uint8_t key[16],
                        const uint8_t *iv, size_t iv_len,
                        const uint8_t *aad, size_t aad_len,
                        const uint8_t *in, size_t len,
                        uint8_t *out, uint8_t tag[16])
{
    (void)ctx;
    (void)iv;
    (void)aad;
    if (key == NULL || iv_len > 64u || aad_len > 64u) {
        return -1;
    }
    if (len != 0u) {
        memcpy(out, in, len);
    }
    memset(tag, (int)(len + iv_len), 16u);
    return 0;
}

static int fake_decrypt(void *ctx, const uint8_t key[16],
                        const uint8_t *iv, size_t iv_len,
                        const uint8_t *aad, size_t aad_len,
                        const uint8_t *in, size_t len,
                        uint8_t *out, const uint8_t tag[16])
{
    (void)ctx;
    (void)key;
    (void)iv;
    (void)iv_len;
    (void)aad;
    (void)aad_len;
    if (tag == NULL) {
        return -1;
    }
    if (len != 0u) {
        memcpy(out, in, len);
    }
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    nd_crypto_port_t crypto;
    nd_dlms_security_ctx_t security;
    uint8_t sealed[160];
    uint8_t opened[128];
    size_t sealed_len = 0u;
    size_t opened_len = 0u;
    uint32_t frame_counter = 0u;
    size_t plain_len;

    if (size == 0u) {
        return 0;
    }
    memset(&crypto, 0, sizeof(crypto));
    memset(&security, 0, sizeof(security));
    crypto.aes_gcm_encrypt = fake_encrypt;
    crypto.aes_gcm_decrypt = fake_decrypt;
    memcpy(security.guek, data, size < 16u ? size : 16u);
    memcpy(security.server_system_title, data,
           size < 8u ? size : 8u);
    memcpy(security.client_system_title, data,
           size < 8u ? size : 8u);
    security.fc_tx = (uint32_t)data[0];
    plain_len = size < 64u ? size : 64u;
    (void)nd_dlms_security_seal(&crypto, &security, data, plain_len,
                                sealed, sizeof(sealed), &sealed_len);
    (void)nd_dlms_security_open(&crypto, &security, data, size,
                                opened, sizeof(opened), &opened_len,
                                &frame_counter);
    if (sealed_len != 0u && sealed_len <= sizeof(opened)) {
        (void)nd_dlms_security_open(&crypto, &security, sealed, sealed_len,
                                    opened, sizeof(opened), &opened_len,
                                    &frame_counter);
    }
    return 0;
}
