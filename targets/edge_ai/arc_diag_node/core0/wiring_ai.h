#ifndef ND_TARGET_EDGE_AI_WIRING_AI_H
#define ND_TARGET_EDGE_AI_WIRING_AI_H

#include <stdint.h>

#include "components/ai/runner/ai.h"

/* The composition root owns the one static Tensor Scratch Arena and the
 * signed model asset. s_npu_tensor_arena is the .bss symbol the ELF budget
 * and the linker map must show. */
#define ND_ARC_DIAG_ARENA_BYTES 128u

extern uint8_t s_npu_tensor_arena[ND_ARC_DIAG_ARENA_BYTES];

/* 224-byte signed model test asset; the C array is generated from
 * models/arc_diag_v1.aim and the acceptance case pins the two byte-for-byte. */
extern const uint8_t arc_diag_model_asset[];
extern const uint32_t arc_diag_model_bytes;

void wiring_ai_model(nd_model_blob_t *blob);
const uint8_t *wiring_ai_expected_schema(void);

/* Ed25519 verifier seam. The image binds the real RFC 8032 verifier in
 * components/security/ed25519; the model asset rejects without the matching
 * test key. */
nd_ota_verify_port_t wiring_ai_verify_port(void);

#endif
