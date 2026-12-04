#include "targets/edge_ai/arc_diag_node/core0/wiring_ai.h"

#include <stddef.h>

#include "components/services/ota_verify/ota_verify.h"

/* 224-byte signed model test asset; the C array is generated from
 * models/arc_diag_v1.aim and the acceptance case pins the two byte-for-byte. */
extern const uint8_t arc_diag_model_asset[];
extern const uint32_t arc_diag_model_bytes;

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

/* Recorded test-vector public key. The production bootloader provisions the
 * real Ed25519 verifier and key pair; this image does not trust the asset. */
static const uint8_t s_model_public_key[ND_OTA_PUBLIC_KEY_LEN] = {
    0x0f, 0x1b, 0xcb, 0x99, 0xf5, 0xad, 0x21, 0xc1,
    0xb4, 0x75, 0xdd, 0x0e, 0x7a, 0x4e, 0x5a, 0x1f,
    0xfb, 0x95, 0xb5, 0x35, 0x6a, 0x3b, 0xa6, 0x91,
    0xc5, 0xa1, 0xdc, 0x8f, 0x00, 0xa7, 0x34, 0x66
};

static int model_verify_stub(void *ctx,
                             const uint8_t public_key[ND_OTA_PUBLIC_KEY_LEN],
                             const uint8_t signature[ND_OTA_SIGNATURE_LEN],
                             const uint8_t *message, size_t message_len)
{
    (void)ctx;
    (void)public_key;
    (void)signature;
    (void)message;
    (void)message_len;
    /* Fail closed: an unprovisioned node never runs an unverified model. */
    return 0;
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

    port.verify = model_verify_stub;
    port.ctx = NULL;
    port.public_key = s_model_public_key;
    return port;
}
