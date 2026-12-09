#ifndef ND_TESTS_SUPPORT_AI_MODEL_FIXTURE_H
#define ND_TESTS_SUPPORT_AI_MODEL_FIXTURE_H

#include <stddef.h>
#include <stdint.h>

#include "components/services/ota_verify/ota_verify.h"

/* The signed model test asset is committed as models/arc_diag_v1.aim and
 * linked from core0/model_asset.c. The Ed25519 signature is a real RFC 8032
 * signature over the 48-byte prefix under the committed test public key; the
 * host fixture binds components/security/ed25519 and verifies it. */
extern const uint8_t arc_diag_model_asset[];
extern const uint32_t arc_diag_model_bytes;

size_t ai_test_model_size(void);
const uint8_t *ai_test_expected_schema(void);
const uint8_t *ai_test_public_key(void);

/* Real Ed25519 port over the committed asset, mirroring the target wiring. */
nd_ota_verify_port_t ai_test_verify_port(void);
int ai_test_verify_reject(void *ctx,
                          const uint8_t public_key[ND_OTA_PUBLIC_KEY_LEN],
                          const uint8_t signature[ND_OTA_SIGNATURE_LEN],
                          const uint8_t *message, size_t message_len);

#endif
