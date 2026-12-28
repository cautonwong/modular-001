#include "components/ai/runner/ai.h"

#include <string.h>

struct nd_ai_runner {
    nd_ai_config_t config;
    volatile nd_ai_state_t state;
    nd_model_view_t view;
    nd_ai_arena_plan_t plan;
    const uint8_t *input;
    uint32_t deadline_ms;
    nd_ai_diag_result_t result;
    volatile uint8_t done_flag;
    volatile uint8_t fault_latched;
    uint8_t emitted;
    uint8_t have_submit;
    uint8_t mask_held;
    uint8_t loaded;
    uint32_t current_epoch;
    uint32_t last_submit_epoch;
    uint32_t stale_drop_count;
};

_Static_assert(sizeof(struct nd_ai_runner) <= ND_AI_RUNNER_STORAGE_BYTES,
               "nd_ai_runner_storage_t is too small");
_Static_assert(_Alignof(struct nd_ai_runner)
                   <= _Alignof(nd_ai_runner_storage_t),
               "nd_ai_runner_storage_t is under-aligned");

static void gate_off(nd_ai_runner_t *runner)
{
    if (runner->config.npu->power_gate != NULL) {
        (void)runner->config.npu->power_gate(runner->config.npu->ctx, 0);
    }
}

static void release_vote(nd_ai_runner_t *runner)
{
    if ((runner->mask_held != 0u) && (runner->config.power->release != NULL)) {
        (void)runner->config.power->release(runner->config.power->ctx);
        runner->mask_held = 0u;
    }
}

static void settle(nd_ai_runner_t *runner, nd_ai_state_t state)
{
    runner->state = state;
    runner->emitted = 1u;
    /* Gate first, then drop the vote: the power FSM never observes an idle
     * mask while the NPU domain is still powered. */
    gate_off(runner);
    release_vote(runner);
}

static void finish(nd_ai_runner_t *runner, nd_ai_state_t state, uint8_t valid)
{
    if (runner->emitted != 0u) {
        return;
    }
    if (runner->fault_latched != 0u) {
        state = AI_FAULT;
        valid = 0u;
        runner->result.label = 0u;
        runner->result.confidence_q15 = 0;
    }
    runner->result.valid = valid;
    settle(runner, state);
    if (runner->config.emit != NULL) {
        runner->config.emit(runner->config.emit_ctx, &runner->result);
    }
}

static nd_ai_state_t fault(nd_ai_runner_t *runner)
{
    runner->result.label = 0u;
    runner->result.confidence_q15 = 0;
    finish(runner, AI_FAULT, 0u);
    return AI_FAULT;
}

static nd_ai_status_t fail_load(nd_ai_runner_t *runner, nd_ai_status_t status)
{
    runner->loaded = 0u;
    (void)fault(runner);
    return status;
}

nd_ai_runner_t *nd_ai_init(nd_ai_runner_storage_t *storage,
                           const nd_ai_config_t *config)
{
    nd_ai_runner_t *runner = (nd_ai_runner_t *)(void *)storage;

    if ((storage == NULL) || (config == NULL)) {
        return NULL;
    }
    if ((config->model.bytes == NULL) || (config->model.length == 0u)
        || (config->expected_schema_sha256 == NULL)
        || (config->arena == NULL) || (config->arena_bytes == 0u)
        || (config->npu == NULL) || (config->npu->submit == NULL)
        || (config->npu->power_gate == NULL)
        || (config->power == NULL) || (config->power->hold == NULL)
        || (config->power->release == NULL)
        || (config->verify.verify == NULL)
        || (config->verify.public_key == NULL)) {
        return NULL;
    }
    if (((uintptr_t)config->arena % ND_AI_ARENA_ALIGN) != 0u) {
        return NULL;
    }
    /* The deadline comparison is signed; a timeout above INT32_MAX would be
     * negative and fault the first run immediately. */
    if (config->timeout_ms > (uint32_t)INT32_MAX) {
        return NULL;
    }
    memset(runner, 0, sizeof(*runner));
    runner->config = *config;
    if (runner->config.timeout_ms == 0u) {
        runner->config.timeout_ms = ND_AI_DEFAULT_TIMEOUT_MS;
    }
    runner->state = AI_IDLE;
    return runner;
}

nd_ai_status_t nd_ai_load_model(nd_ai_runner_t *runner)
{
    nd_ota_verify_result_t verified;
    size_t payload_len;
    nd_model_view_t view;
    nd_ai_arena_plan_t plan;

    if (runner == NULL) {
        return ND_AI_ERR_ARGUMENT;
    }
    if (runner->state != AI_IDLE) {
        return ND_AI_ERR_STATE;
    }
    if (runner->config.model.length < sizeof(nd_signed_hdr_t)) {
        return fail_load(runner, ND_AI_ERR_SIGNATURE);
    }
    payload_len = runner->config.model.length - sizeof(nd_signed_hdr_t);
    verified = nd_ota_verify_image(
        &runner->config.verify, runner->config.model.bytes,
        runner->config.model.length,
        runner->config.model.bytes + sizeof(nd_signed_hdr_t), payload_len,
        runner->config.rollback_counter);
    if (verified != ND_OTA_VERIFY_OK) {
        return fail_load(runner, ND_AI_ERR_SIGNATURE);
    }
    if (nd_model_parse(runner->config.model.bytes + sizeof(nd_signed_hdr_t),
                       payload_len, &view) != 0) {
        return fail_load(runner, ND_AI_ERR_MODEL);
    }
    if (memcmp(view.schema_sha256, runner->config.expected_schema_sha256,
               ND_MODEL_SCHEMA_HASH_BYTES) != 0) {
        return fail_load(runner, ND_AI_ERR_MODEL);
    }
#if SIZE_MAX > UINT32_MAX
    if (runner->config.arena_bytes > UINT32_MAX) {
        return fail_load(runner, ND_AI_ERR_ARENA);
    }
#endif
    if (nd_model_plan(&view, (uint32_t)runner->config.arena_bytes,
                      &plan) != 0) {
        return fail_load(runner, ND_AI_ERR_ARENA);
    }
    runner->view = view;
    runner->plan = plan;
    runner->loaded = 1u;
    return ND_AI_OK;
}

nd_ai_status_t nd_ai_submit(nd_ai_runner_t *runner, const uint8_t *input,
                            size_t input_bytes, uint32_t now_ms,
                            uint32_t obs_epoch)
{
    (void)now_ms;
    if ((runner == NULL) || (input == NULL)) {
        return ND_AI_ERR_ARGUMENT;
    }
    if ((runner->loaded == 0u) || (runner->state != AI_IDLE)) {
        return ND_AI_ERR_STATE;
    }
    if (input_bytes != (size_t)runner->view.input_bytes) {
        return ND_AI_ERR_ARGUMENT;
    }
    if ((runner->have_submit != 0u)
        && ((int32_t)(obs_epoch - runner->last_submit_epoch) < 0)) {
        return ND_AI_ERR_ARGUMENT;
    }
    if (runner->config.power->hold(runner->config.power->ctx) != 0) {
        return ND_AI_ERR_PORT;
    }
    runner->mask_held = 1u;
    runner->input = input;
    memset(&runner->result, 0, sizeof(runner->result));
    runner->result.obs_epoch = obs_epoch;
    runner->fault_latched = 0u;
    runner->emitted = 0u;
    runner->have_submit = 1u;
    runner->last_submit_epoch = obs_epoch;
    if ((int32_t)(obs_epoch - runner->current_epoch) > 0) {
        runner->current_epoch = obs_epoch;
    }
    runner->state = AI_PREPROCESS;
    return ND_AI_OK;
}

nd_ai_status_t nd_ai_run(nd_ai_runner_t *runner, const uint8_t *input,
                         size_t input_bytes, uint32_t now_ms)
{
    if (runner == NULL) {
        return ND_AI_ERR_ARGUMENT;
    }
    return nd_ai_submit(runner, input, input_bytes, now_ms,
                        runner->current_epoch);
}

int nd_ai_observe(nd_ai_runner_t *runner, uint32_t obs_epoch)
{
    if (runner == NULL) {
        return -1;
    }
    if ((int32_t)(obs_epoch - runner->current_epoch) < 0) {
        return -1;
    }
    runner->current_epoch = obs_epoch;
    return 0;
}

uint32_t nd_ai_stale_drop_count(const nd_ai_runner_t *runner)
{
    return runner == NULL ? 0u : runner->stale_drop_count;
}

static int result_stale(const nd_ai_runner_t *runner)
{
    if (runner->config.max_age_epochs == 0u) {
        return 0;
    }
    return (uint32_t)(runner->current_epoch - runner->result.obs_epoch)
           > runner->config.max_age_epochs;
}

static void postprocess(nd_ai_runner_t *runner)
{
    const uint8_t *output = runner->config.arena + runner->plan.output_offset;
    uint32_t count = runner->plan.output_bytes;
    uint32_t best_index = 0u;
    int32_t best_value = 0;
    int32_t confidence;
    uint32_t index;

    for (index = 0u; index < count; index++) {
        int32_t value;

        if (runner->view.output_dtype == (uint8_t)ND_MODEL_DTYPE_UINT8) {
            value = (int32_t)output[index] - 128;
        } else {
            value = (int32_t)((const int8_t *)(const void *)output)[index];
        }
        if ((index == 0u) || (value > best_value)) {
            best_value = value;
            best_index = index;
        }
    }
    confidence = ((best_value + 128) * 32767) / 255;
    if (confidence < 0) {
        confidence = 0;
    }
    if (confidence > 32767) {
        confidence = 32767;
    }
    runner->result.label = (uint16_t)best_index;
    runner->result.confidence_q15 = (int16_t)confidence;
    if (result_stale(runner)) {
        runner->stale_drop_count++;
        runner->result.label = 0u;
        runner->result.confidence_q15 = 0;
        runner->result.valid = 0u;
        settle(runner, AI_DONE);
        return;
    }
    finish(runner, AI_DONE,
           confidence >= ND_AI_CONFIDENCE_MIN_Q15 ? 1u : 0u);
}

nd_ai_state_t nd_ai_step(nd_ai_runner_t *runner, uint32_t now_ms)
{
    if (runner == NULL) {
        return AI_IDLE;
    }
    if ((runner->state == AI_DONE) || (runner->state == AI_FAULT)) {
        runner->state = AI_IDLE;
        runner->fault_latched = 0u;
        return AI_IDLE;
    }
    if ((runner->fault_latched != 0u) && (runner->state != AI_IDLE)) {
        runner->result.label = 0u;
        runner->result.confidence_q15 = 0;
        finish(runner, AI_FAULT, 0u);
        return runner->state;
    }
    switch (runner->state) {
    case AI_PREPROCESS:
        memcpy(runner->config.arena + runner->plan.input_offset,
               runner->input, (size_t)runner->plan.input_bytes);
        memset(runner->config.arena + runner->plan.output_offset, 0,
               (size_t)runner->plan.output_bytes);
        if (runner->fault_latched == 0u) {
            runner->state = AI_DMA_SUBMIT;
        }
        break;
    case AI_DMA_SUBMIT:
        if (runner->config.npu->power_gate(runner->config.npu->ctx, 1) != 0) {
            return fault(runner);
        }
        if ((runner->fault_latched != 0u) || (runner->state == AI_FAULT)) {
            return runner->state; /* preempted while powering the rail */
        }
        /* Clear any done left by a previous or stale IRQ right before the
         * job is submitted; a brownout may already have faulted the run. */
        runner->done_flag = 0u;
        if (runner->config.npu->submit(
                runner->config.npu->ctx, runner->view.weights,
                runner->view.weights_bytes, runner->plan.input_offset,
                runner->plan.input_bytes, runner->plan.output_offset,
                runner->plan.output_bytes) != 0) {
            return fault(runner);
        }
        if ((runner->fault_latched != 0u) || (runner->state == AI_FAULT)) {
            return runner->state; /* preempted during submit: keep the fault */
        }
        runner->deadline_ms = now_ms + runner->config.timeout_ms;
        if (runner->fault_latched == 0u) {
            runner->state = AI_WAIT_NPU_IRQ;
        }
        break;
    case AI_WAIT_NPU_IRQ:
        if (runner->fault_latched != 0u) {
            return runner->state;
        }
        if (runner->done_flag != 0u) {
            runner->done_flag = 0u;
            if (runner->fault_latched == 0u) {
                runner->state = AI_POSTPROCESS;
            }
        } else if ((int32_t)(now_ms - runner->deadline_ms) >= 0) {
            return fault(runner);
        }
        break;
    case AI_POSTPROCESS:
        if (runner->fault_latched != 0u) {
            return runner->state;
        }
        postprocess(runner);
        break;
    case AI_DONE:
    case AI_FAULT:
        runner->state = AI_IDLE;
        break;
    case AI_IDLE:
    default:
        break;
    }
    return runner->state;
}

void nd_ai_npu_done(nd_ai_runner_t *runner)
{
    if (runner != NULL) {
        runner->done_flag = 1u;
    }
}

void nd_ai_brownout(nd_ai_runner_t *runner)
{
    if (runner == NULL) {
        return;
    }
    /* The rail goes down before any power-fail record is written. */
    gate_off(runner);
    if ((runner->state != AI_IDLE) && (runner->state != AI_DONE)
        && (runner->state != AI_FAULT)) {
        runner->fault_latched = 1u;
        runner->result.label = 0u;
        runner->result.confidence_q15 = 0;
        finish(runner, AI_FAULT, 0u);
    }
}

nd_ai_state_t nd_ai_state(const nd_ai_runner_t *runner)
{
    return runner == NULL ? AI_IDLE : runner->state;
}

int nd_ai_loaded(const nd_ai_runner_t *runner)
{
    return runner == NULL ? 0 : (int)runner->loaded;
}

const nd_ai_diag_result_t *nd_ai_last_result(const nd_ai_runner_t *runner)
{
    return runner == NULL ? NULL : &runner->result;
}
