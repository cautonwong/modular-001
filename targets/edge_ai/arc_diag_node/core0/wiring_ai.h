#ifndef ND_TARGET_EDGE_AI_WIRING_AI_H
#define ND_TARGET_EDGE_AI_WIRING_AI_H

#include <stdint.h>

#include "components/ai/runner/ai.h"

/* The composition root owns the one static Tensor Scratch Arena and the
 * signed model asset. s_npu_tensor_arena is the .bss symbol the ELF budget
 * and the linker map must show. */
#define ND_ARC_DIAG_ARENA_BYTES 128u

extern uint8_t s_npu_tensor_arena[ND_ARC_DIAG_ARENA_BYTES];

void wiring_ai_model(nd_model_blob_t *blob);
const uint8_t *wiring_ai_expected_schema(void);

/* Ed25519 verifier seam. The production bootloader links the real verifier;
 * this build binds a fail-closed stub so an unprovisioned node rejects the
 * model instead of trusting it. */
nd_ota_verify_port_t wiring_ai_verify_port(void);

#endif
