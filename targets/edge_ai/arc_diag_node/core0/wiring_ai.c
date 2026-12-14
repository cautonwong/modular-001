#include "targets/edge_ai/arc_diag_node/core0/wiring_ai.h"

#include <stddef.h>

#include "components/security/ed25519/include/nd_ed25519.h"
#include "components/services/ota_verify/ota_verify.h"

/* The 224-byte signed model test asset declarations live in wiring_ai.h;
 * the C array is generated from models/arc_diag_v1.aim and the acceptance
 * case pins the two byte-for-byte; the composition root sees the types
 * without a file-local extern declaration. */

/* The arena lives in .bss, is caller-owned and is never heap-allocated. The
 * linker map and the ELF budget must show this exact symbol. */
uint8_t s_npu_tensor_arena[ND_ARC_DIAG_ARENA_BYTES]
    __attribute__((aligned(ND_AI_ARENA_ALIGN)));

/* Tensor Schema hash the runtime was compiled for: SHA-256("arc_diag_q8_v1").
 * A model whose signed header carries another layout is rejected. */
static const uint8_t s_expected_schema[ND_MODEL_SCHEMA_HASH_BYTES] = {
    0x96, 0x09, 0x25, 0x08, 0xac, 0x30, 0xab, 0x1a,
    0xff, 0x20, 0x65, 0xda, 0xfd, 0x9b, 0xa9, 0x0d,
    0xf5, 0xe1, 0x04, 0x85, 0x0b, 0x05, 0xd2, 0x3a,
    0x11, 0xa5, 0xfd, 0x2d, 0xc5, 0x0b, 0xfb, 0xea
};

/* Committed Ed25519 test public key. The 32-byte seed is derived from
 * SHA-256("hfp-w4-04 arc_diag test key") and is not a production key; the
 * production bootloader provisions its own key pair. */
static const uint8_t s_model_public_key[ND_OTA_PUBLIC_KEY_LEN] = {
    0xb1, 0x26, 0x49, 0x8b, 0xed, 0x61, 0x7e, 0x39,
    0xb7, 0x01, 0x50, 0x25, 0xa3, 0x9f, 0x79, 0xf8,
    0x6b, 0x50, 0xff, 0x22, 0x9a, 0x1d, 0x38, 0x9a,
    0xfc, 0x8a, 0x61, 0x3a, 0x1c, 0x4f, 0x87, 0xf2
};

static int model_verify(void *ctx,
                        const uint8_t public_key[ND_OTA_PUBLIC_KEY_LEN],
                        const uint8_t signature[ND_OTA_SIGNATURE_LEN],
                        const uint8_t *message, size_t message_len)
{
    return nd_ed25519_ota_verify(ctx, public_key, signature, message,
                                 message_len);
}

void wiring_ai_model(nd_model_blob_t *blob)
{
    if (blob != NULL) {
        blob->bytes = arc_diag_model_asset;
        blob->length = (size_t)arc_diag_model_bytes;
    }
}

const uint8_t *wiring_ai_expected_schema(void)
{
    return s_expected_schema;
}

nd_ota_verify_port_t wiring_ai_verify_port(void)
{
    nd_ota_verify_port_t port;

    port.verify = model_verify;
    port.ctx = NULL;
    port.public_key = s_model_public_key;
    return port;
}
