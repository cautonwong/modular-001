#ifndef ND_COMPONENTS_AI_RUNNER_AI_H
#define ND_COMPONENTS_AI_RUNNER_AI_H

#include <stddef.h>
#include <stdint.h>

#include "components/ai/runner/model.h"
#include "components/services/ota_verify/ota_verify.h"
#include "domains/telemetry/ai/diagnostic.h"

/* Non-blocking NPU inference shell. The runner owns the state machine and
 * the arena slices; the vendor NPU and the power vote arrive as
 * consumer-defined ports bound once in the composition root. No vendor SDK
 * type appears here and no call blocks on the NPU. */

typedef enum {
    AI_IDLE = 0,
    AI_PREPROCESS,
    AI_DMA_SUBMIT,
    AI_WAIT_NPU_IRQ,
    AI_POSTPROCESS,
    AI_DONE,
    AI_FAULT
} nd_ai_state_t;

typedef enum {
    ND_AI_OK = 0,
    ND_AI_ERR_ARGUMENT = -1,
    ND_AI_ERR_STATE = -2,
    ND_AI_ERR_SIGNATURE = -3,
    ND_AI_ERR_MODEL = -4,
    ND_AI_ERR_ARENA = -5,
    ND_AI_ERR_PORT = -6
} nd_ai_status_t;

#define ND_AI_ARENA_ALIGN 16u
#define ND_AI_RUNNER_STORAGE_BYTES 256u
#define ND_AI_DEFAULT_TIMEOUT_MS 50u
#define ND_AI_CONFIDENCE_MIN_Q15 16384

typedef struct {
    const uint8_t *bytes;
    size_t length;
} nd_model_blob_t;

typedef struct {
    void *ctx;
    int (*submit)(void *ctx, const uint8_t *weights, uint32_t weights_bytes,
                  uint32_t input_offset, uint32_t input_bytes,
                  uint32_t output_offset, uint32_t output_bytes);
    int (*power_gate)(void *ctx, int on);
} nd_ai_npu_port_t;

/* The runner holds this vote for exactly the active inference window. The
 * composition root maps it to ND_ACTIVE_NPU. */
typedef struct {
    void *ctx;
    int (*hold)(void *ctx);
    int (*release)(void *ctx);
} nd_ai_power_port_t;

typedef void (*nd_ai_emit_fn)(void *ctx, const nd_ai_diag_result_t *result);

typedef struct {
    nd_model_blob_t model;
    const uint8_t *expected_schema_sha256; /* ND_MODEL_SCHEMA_HASH_BYTES */
    uint32_t rollback_counter;
    nd_ota_verify_port_t verify;
    uint8_t *arena; /* caller-owned, 16-byte aligned, static */
    size_t arena_bytes;
    const nd_ai_npu_port_t *npu;
    const nd_ai_power_port_t *power;
    nd_ai_emit_fn emit;
    void *emit_ctx;
    uint32_t timeout_ms; /* 0 selects ND_AI_DEFAULT_TIMEOUT_MS */
    uint32_t max_age_epochs; /* 0 disables stale-result dropping */
} nd_ai_config_t;

typedef union {
    uint64_t align;
    uint8_t bytes[ND_AI_RUNNER_STORAGE_BYTES];
} nd_ai_runner_storage_t;

typedef struct nd_ai_runner nd_ai_runner_t;

/* Validate the static configuration. Returns NULL on a missing port, a
 * misaligned arena or an undersized arena storage. */
nd_ai_runner_t *nd_ai_init(nd_ai_runner_storage_t *storage,
                           const nd_ai_config_t *config);

/* Verify the signed model (Ed25519 over the header prefix, payload SHA-256,
 * anti-rollback), parse the tensor metadata and check the schema hash and
 * arena slice. Any failure latches AI_FAULT with valid=0. */
nd_ai_status_t nd_ai_load_model(nd_ai_runner_t *runner);

/* Start one inference. The input must stay valid until the next step. */
nd_ai_status_t nd_ai_run(nd_ai_runner_t *runner, const uint8_t *input,
                         size_t input_bytes, uint32_t now_ms);

/* Start one inference tagged with a monotonic observation epoch. A
 * regression below the previous submission is rejected with
 * ND_AI_ERR_ARGUMENT. When max_age_epochs is non-zero and the current epoch
 * has advanced more than that window before completion, the stale result is
 * dropped without emitting and stale_drop_count increments. */
nd_ai_status_t nd_ai_submit(nd_ai_runner_t *runner, const uint8_t *input,
                            size_t input_bytes, uint32_t now_ms,
                            uint32_t obs_epoch);

/* Advance the current observation epoch. Returns 0 on a monotonic advance,
 * -1 on a regression. Equal epochs are accepted. */
int nd_ai_observe(nd_ai_runner_t *runner, uint32_t obs_epoch);

/* Number of inference results discarded because their observation epoch was
 * older than max_age_epochs at completion. */
uint32_t nd_ai_stale_drop_count(const nd_ai_runner_t *runner);

/* Advance the non-blocking state machine. Completed runs enter AI_DONE or
 * AI_FAULT and report through the emit port; the next step returns to
 * AI_IDLE. */
nd_ai_state_t nd_ai_step(nd_ai_runner_t *runner, uint32_t now_ms);

/* Completion notification from the NPU IRQ path. ISR-safe: sets one flag. */
void nd_ai_npu_done(nd_ai_runner_t *runner);

/* Power-fail preemption: gate the NPU off immediately, release the active
 * vote and latch valid=0. Never blocks and never touches the harness. */
void nd_ai_brownout(nd_ai_runner_t *runner);

nd_ai_state_t nd_ai_state(const nd_ai_runner_t *runner);
int nd_ai_loaded(const nd_ai_runner_t *runner);
const nd_ai_diag_result_t *nd_ai_last_result(const nd_ai_runner_t *runner);

#endif
