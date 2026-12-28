#include "unity.h"

#include <string.h>

#include "components/ai/runner/ai.h"
#include "components/ai/runner/model.h"
#include "domains/common/brownout_delta.h"
#include "domains/common/power_fsm.h"
#include "support/ai_model_fixture.h"

static nd_ai_runner_storage_t runner_storage;
static nd_ai_runner_t *runner;
static uint8_t test_arena[256] __attribute__((aligned(ND_AI_ARENA_ALIGN)));
static uint8_t input[64];
static nd_power_fsm_storage_t fsm_storage;
static nd_power_fsm_t *fsm;
static nd_ai_diag_result_t emitted;
static uint32_t emit_count;
static uint32_t submit_count;
static uint32_t gate_off_count;
static uint32_t sequence;
static uint32_t gate_sequence;
static uint32_t delta_sequence;
static int submit_should_fail;
static int submit_triggers_brownout;
static int gate_triggers_brownout;
static int8_t fake_logits[4];

static int fake_submit(void *ctx, const uint8_t *weights, uint32_t weights_bytes,
                       uint32_t input_offset, uint32_t input_bytes,
                       uint32_t output_offset, uint32_t output_bytes)
{
    (void)ctx;
    TEST_ASSERT_NOT_NULL(weights);
    TEST_ASSERT_EQUAL_UINT32(32u, weights_bytes);
    TEST_ASSERT_EQUAL_UINT32(0u, input_offset);
    TEST_ASSERT_EQUAL_UINT32(64u, input_bytes);
    TEST_ASSERT_EQUAL_UINT32(64u, output_offset);
    TEST_ASSERT_EQUAL_UINT32(4u, output_bytes);
    submit_count++;
    if (submit_triggers_brownout != 0) {
        nd_ai_brownout(runner);
    }
    if (submit_should_fail != 0) {
        return -1;
    }
    memcpy(test_arena + output_offset, fake_logits, sizeof(fake_logits));
    return 0;
}

static int fake_gate(void *ctx, int on)
{
    (void)ctx;
    if (on == 0) {
        gate_off_count++;
        gate_sequence = ++sequence;
    } else if (gate_triggers_brownout != 0) {
        nd_ai_brownout(runner);
    }
    return 0;
}

static int fake_hold(void *ctx)
{
    return nd_power_fsm_hold((nd_power_fsm_t *)ctx, ND_ACTIVE_NPU);
}

static int fake_release(void *ctx)
{
    return nd_power_fsm_release((nd_power_fsm_t *)ctx, ND_ACTIVE_NPU);
}

static void fake_emit(void *ctx, const nd_ai_diag_result_t *result)
{
    (void)ctx;
    emitted = *result;
    emit_count++;
}

static const nd_ai_npu_port_t npu_port = {
    .ctx = NULL,
    .submit = fake_submit,
    .power_gate = fake_gate,
};

static nd_ai_power_port_t power_port = {
    .ctx = NULL,
    .hold = fake_hold,
    .release = fake_release,
};

static nd_ai_runner_t *make_runner_with(size_t arena_bytes,
                                        uint32_t max_age_epochs)
{
    nd_ai_config_t config;

    memset(&config, 0, sizeof(config));
    config.model.bytes = arc_diag_model_asset;
    config.model.length = ai_test_model_size();
    config.expected_schema_sha256 = ai_test_expected_schema();
    config.rollback_counter = 3u;
    config.verify = ai_test_verify_port();
    config.arena = test_arena;
    config.arena_bytes = arena_bytes;
    config.npu = &npu_port;
    config.power = &power_port;
    config.emit = fake_emit;
    config.emit_ctx = NULL;
    config.timeout_ms = 10u;
    config.max_age_epochs = max_age_epochs;
    return nd_ai_init(&runner_storage, &config);
}

static nd_ai_runner_t *make_runner(size_t arena_bytes)
{
    return make_runner_with(arena_bytes, 0u);
}

static void start_inference(nd_ai_runner_t *ai)
{
    TEST_ASSERT_EQUAL_INT(ND_AI_OK, nd_ai_load_model(ai));
    TEST_ASSERT_EQUAL_INT(1, nd_ai_loaded(ai));
    TEST_ASSERT_EQUAL_INT(ND_AI_OK, nd_ai_run(ai, input, sizeof(input), 0u));
    TEST_ASSERT_EQUAL_INT(AI_PREPROCESS, nd_ai_state(ai));
}

void setUp(void)
{
    memset(&runner_storage, 0, sizeof(runner_storage));
    memset(test_arena, 0, sizeof(test_arena));
    memset(input, 0x11, sizeof(input));
    runner = NULL;
    memset(&emitted, 0, sizeof(emitted));
    emit_count = 0u;
    submit_count = 0u;
    gate_off_count = 0u;
    sequence = 0u;
    gate_sequence = 0u;
    delta_sequence = 0u;
    submit_should_fail = 0;
    submit_triggers_brownout = 0;
    gate_triggers_brownout = 0;
    fake_logits[0] = 10;
    fake_logits[1] = 120;
    fake_logits[2] = -5;
    fake_logits[3] = 30;
    fsm = nd_power_fsm_init(&fsm_storage);
    power_port.ctx = fsm;
}

void tearDown(void)
{
}

static void test_async_state_machine_reaches_done(void)
{
    runner = make_runner(sizeof(test_arena));
    TEST_ASSERT_NOT_NULL(runner);
    start_inference(runner);
    TEST_ASSERT_EQUAL_INT(1, nd_power_fsm_active(fsm, ND_ACTIVE_NPU));

    TEST_ASSERT_EQUAL_INT(AI_DMA_SUBMIT, nd_ai_step(runner, 1u));
    TEST_ASSERT_EQUAL_INT(AI_WAIT_NPU_IRQ, nd_ai_step(runner, 2u));
    TEST_ASSERT_EQUAL_UINT32(1u, submit_count);
    nd_ai_npu_done(runner);
    TEST_ASSERT_EQUAL_INT(AI_POSTPROCESS, nd_ai_step(runner, 3u));
    TEST_ASSERT_EQUAL_INT(AI_DONE, nd_ai_step(runner, 4u));

    TEST_ASSERT_EQUAL_UINT8(1u, emitted.valid);
    TEST_ASSERT_EQUAL_UINT16(1u, emitted.label);
    TEST_ASSERT_EQUAL_INT16(31867, emitted.confidence_q15);
    TEST_ASSERT_EQUAL_UINT32(1u, emit_count);
    TEST_ASSERT_EQUAL_INT(0, nd_power_fsm_active(fsm, ND_ACTIVE_NPU));
    TEST_ASSERT_TRUE(gate_off_count > 0u);
    TEST_ASSERT_EQUAL_INT(AI_IDLE, nd_ai_step(runner, 5u));
}

static void test_tampered_model_is_rejected(void)
{
    static uint8_t tampered[224];
    nd_ai_config_t config;

    TEST_ASSERT_EQUAL_UINT32(224u, (uint32_t)ai_test_model_size());
    memcpy(tampered, arc_diag_model_asset, sizeof(tampered));
    tampered[120] ^= 0x01u; /* inside the signed payload */
    memset(&config, 0, sizeof(config));
    config.model.bytes = tampered;
    config.model.length = sizeof(tampered);
    config.expected_schema_sha256 = ai_test_expected_schema();
    config.rollback_counter = 3u;
    config.verify = ai_test_verify_port();
    config.arena = test_arena;
    config.arena_bytes = sizeof(test_arena);
    config.npu = &npu_port;
    config.power = &power_port;
    config.emit = fake_emit;
    runner = nd_ai_init(&runner_storage, &config);
    TEST_ASSERT_NOT_NULL(runner);
    TEST_ASSERT_EQUAL_INT(ND_AI_ERR_SIGNATURE, nd_ai_load_model(runner));
    TEST_ASSERT_EQUAL_INT(0, nd_ai_loaded(runner));
    TEST_ASSERT_EQUAL_INT(AI_FAULT, nd_ai_state(runner));
    TEST_ASSERT_EQUAL_UINT32(1u, emit_count);
    TEST_ASSERT_EQUAL_UINT8(0u, emitted.valid);
    TEST_ASSERT_EQUAL_INT(AI_IDLE, nd_ai_step(runner, 0u));
}

static void test_signature_port_rejection_fails_closed(void)
{
    nd_ai_config_t config;

    memset(&config, 0, sizeof(config));
    config.model.bytes = arc_diag_model_asset;
    config.model.length = ai_test_model_size();
    config.expected_schema_sha256 = ai_test_expected_schema();
    config.rollback_counter = 3u;
    config.verify.verify = ai_test_verify_reject;
    config.verify.public_key = ai_test_public_key();
    config.arena = test_arena;
    config.arena_bytes = sizeof(test_arena);
    config.npu = &npu_port;
    config.power = &power_port;
    config.emit = fake_emit;
    runner = nd_ai_init(&runner_storage, &config);
    TEST_ASSERT_NOT_NULL(runner);
    TEST_ASSERT_EQUAL_INT(ND_AI_ERR_SIGNATURE, nd_ai_load_model(runner));
    TEST_ASSERT_EQUAL_UINT8(0u, emitted.valid);
}

static void test_rollback_counter_is_rejected(void)
{
    nd_ai_config_t config;

    memset(&config, 0, sizeof(config));
    config.model.bytes = arc_diag_model_asset;
    config.model.length = ai_test_model_size();
    config.expected_schema_sha256 = ai_test_expected_schema();
    config.rollback_counter = 4u;
    config.verify = ai_test_verify_port();
    config.arena = test_arena;
    config.arena_bytes = sizeof(test_arena);
    config.npu = &npu_port;
    config.power = &power_port;
    config.emit = fake_emit;
    runner = nd_ai_init(&runner_storage, &config);
    TEST_ASSERT_NOT_NULL(runner);
    TEST_ASSERT_EQUAL_INT(ND_AI_ERR_SIGNATURE, nd_ai_load_model(runner));
}

static void test_npu_timeout_fails_safe(void)
{
    runner = make_runner(sizeof(test_arena));
    TEST_ASSERT_NOT_NULL(runner);
    start_inference(runner);
    (void)nd_ai_step(runner, 1u);
    (void)nd_ai_step(runner, 2u);
    TEST_ASSERT_EQUAL_INT(AI_WAIT_NPU_IRQ, nd_ai_state(runner));
    TEST_ASSERT_EQUAL_INT(AI_FAULT, nd_ai_step(runner, 100u));
    TEST_ASSERT_EQUAL_UINT8(0u, emitted.valid);
    TEST_ASSERT_EQUAL_UINT32(1u, emit_count);
    TEST_ASSERT_EQUAL_INT(0, nd_power_fsm_active(fsm, ND_ACTIVE_NPU));
    TEST_ASSERT_EQUAL_INT(AI_IDLE, nd_ai_step(runner, 101u));
}

static void test_low_confidence_is_invalid_not_a_trip(void)
{
    runner = make_runner(sizeof(test_arena));
    TEST_ASSERT_NOT_NULL(runner);
    fake_logits[0] = -100;
    fake_logits[1] = -90;
    fake_logits[2] = -80;
    fake_logits[3] = -70;
    start_inference(runner);
    (void)nd_ai_step(runner, 1u);
    (void)nd_ai_step(runner, 2u);
    nd_ai_npu_done(runner);
    (void)nd_ai_step(runner, 3u);
    TEST_ASSERT_EQUAL_INT(AI_DONE, nd_ai_step(runner, 4u));
    TEST_ASSERT_EQUAL_UINT8(0u, emitted.valid);
    TEST_ASSERT_TRUE(emitted.confidence_q15 < ND_AI_CONFIDENCE_MIN_Q15);
}

static void test_arena_too_small_is_rejected(void)
{
    runner = make_runner(64u);
    TEST_ASSERT_NOT_NULL(runner);
    TEST_ASSERT_EQUAL_INT(ND_AI_ERR_ARENA, nd_ai_load_model(runner));
    TEST_ASSERT_EQUAL_INT(0, nd_ai_loaded(runner));
}

static void test_misaligned_arena_is_rejected(void)
{
    nd_ai_config_t config;

    memset(&config, 0, sizeof(config));
    config.model.bytes = arc_diag_model_asset;
    config.model.length = ai_test_model_size();
    config.expected_schema_sha256 = ai_test_expected_schema();
    config.rollback_counter = 3u;
    config.verify = ai_test_verify_port();
    config.arena = test_arena + 1;
    config.arena_bytes = sizeof(test_arena) - 1u;
    config.npu = &npu_port;
    config.power = &power_port;
    runner = nd_ai_init(&runner_storage, &config);
    TEST_ASSERT_NULL(runner);
}

/* The deadline comparison is signed; a timeout above INT32_MAX would be
 * negative and fault the first run immediately. */
static void test_timeout_above_int32_is_rejected(void)
{
    nd_ai_config_t config;

    memset(&config, 0, sizeof(config));
    config.model.bytes = arc_diag_model_asset;
    config.model.length = ai_test_model_size();
    config.expected_schema_sha256 = ai_test_expected_schema();
    config.rollback_counter = 3u;
    config.verify = ai_test_verify_port();
    config.arena = test_arena;
    config.arena_bytes = sizeof(test_arena);
    config.npu = &npu_port;
    config.power = &power_port;
    config.timeout_ms = (uint32_t)INT32_MAX + 1u;
    runner = nd_ai_init(&runner_storage, &config);
    TEST_ASSERT_NULL(runner);
}

static void test_npu_submit_failure_fails_safe(void)
{
    runner = make_runner(sizeof(test_arena));
    TEST_ASSERT_NOT_NULL(runner);
    submit_should_fail = 1;
    start_inference(runner);
    (void)nd_ai_step(runner, 1u);
    TEST_ASSERT_EQUAL_INT(AI_FAULT, nd_ai_step(runner, 2u));
    TEST_ASSERT_EQUAL_UINT8(0u, emitted.valid);
    TEST_ASSERT_EQUAL_INT(0, nd_power_fsm_active(fsm, ND_ACTIVE_NPU));
}

static void test_brownout_gates_npu_before_delta_commit(void)
{
    nd_power_event_t event = { ND_POWER_EVENT_BROWNOUT, 0u };
    nd_power_effects_t effects;
    nd_brownout_delta_t delta;

    runner = make_runner(sizeof(test_arena));
    TEST_ASSERT_NOT_NULL(runner);
    start_inference(runner);
    (void)nd_ai_step(runner, 1u);
    (void)nd_ai_step(runner, 2u);
    TEST_ASSERT_EQUAL_INT(1, nd_power_fsm_active(fsm, ND_ACTIVE_NPU));

    nd_ai_brownout(runner);
    effects = nd_power_fsm_dispatch(fsm, &event, 0);

    TEST_ASSERT_TRUE((effects & ND_POWER_EFFECT_GATE_NONESSENTIAL) != 0u);
    TEST_ASSERT_TRUE((effects & ND_POWER_EFFECT_COMMIT_DELTA) != 0u);
    nd_brownout_delta_init(&delta);
    nd_brownout_delta_seal(&delta);
    delta_sequence = ++sequence;

    TEST_ASSERT_TRUE(gate_sequence > 0u);
    TEST_ASSERT_TRUE(gate_sequence < delta_sequence);
    TEST_ASSERT_EQUAL_INT(0, nd_power_fsm_active(fsm, ND_ACTIVE_NPU));
    TEST_ASSERT_EQUAL_INT(AI_FAULT, nd_ai_state(runner));
    TEST_ASSERT_EQUAL_UINT8(0u, emitted.valid);
    TEST_ASSERT_EQUAL_INT(ND_POWER_BROWNOUT_SAVING, nd_power_fsm_state(fsm));
}

static void test_diag_log_keeps_only_valid_advisory_results(void)
{
    nd_ai_diag_log_storage_t storage;
    nd_ai_diag_log_t *log = (nd_ai_diag_log_t *)(void *)&storage;
    nd_ai_diag_result_t result = { 2u, 30000, 1u };
    nd_ai_diag_result_t last;

    nd_ai_diag_log_init(log);
    TEST_ASSERT_EQUAL_INT(0, nd_ai_diag_log_append(log, &result, 7u));
    TEST_ASSERT_EQUAL_UINT32(1u, nd_ai_diag_log_valid_count(log));
    TEST_ASSERT_EQUAL_INT(0, nd_ai_diag_log_last(log, &last, NULL));
    TEST_ASSERT_EQUAL_UINT16(2u, last.label);

    result.valid = 0u;
    TEST_ASSERT_EQUAL_INT(0, nd_ai_diag_log_append(log, &result, 8u));
    TEST_ASSERT_EQUAL_UINT32(1u, nd_ai_diag_log_valid_count(log));
    TEST_ASSERT_EQUAL_UINT32(2u, nd_ai_diag_log_count(log));
    TEST_ASSERT_EQUAL_INT(0, nd_ai_diag_log_last(log, &last, NULL));
    TEST_ASSERT_EQUAL_UINT8(0u, last.valid);
}

static void test_stale_done_before_submit_is_ignored(void)
{
    runner = make_runner(sizeof(test_arena));
    TEST_ASSERT_NOT_NULL(runner);
    start_inference(runner);
    /* A late IRQ from a previous run arrives before this job is submitted. */
    nd_ai_npu_done(runner);
    TEST_ASSERT_EQUAL_INT(AI_DMA_SUBMIT, nd_ai_step(runner, 0u));
    TEST_ASSERT_EQUAL_INT(AI_WAIT_NPU_IRQ, nd_ai_step(runner, 0u));
    TEST_ASSERT_EQUAL_INT(AI_WAIT_NPU_IRQ, nd_ai_step(runner, 1u));
    TEST_ASSERT_EQUAL_UINT32(0u, emit_count);
    TEST_ASSERT_EQUAL_UINT32(0u, emitted.valid);
}

static void test_brownout_during_submit_keeps_the_fault(void)
{
    runner = make_runner(sizeof(test_arena));
    TEST_ASSERT_NOT_NULL(runner);
    start_inference(runner);
    submit_triggers_brownout = 1;
    TEST_ASSERT_EQUAL_INT(AI_DMA_SUBMIT, nd_ai_step(runner, 0u));
    TEST_ASSERT_EQUAL_INT(AI_FAULT, nd_ai_step(runner, 0u));
    TEST_ASSERT_EQUAL_UINT32(1u, emit_count);
    TEST_ASSERT_EQUAL_UINT32(0u, emitted.valid);
    /* The fault state must not emit a second time. */
    TEST_ASSERT_EQUAL_INT(AI_IDLE, nd_ai_step(runner, 20u));
    TEST_ASSERT_EQUAL_UINT32(1u, emit_count);
}

static void test_stale_epoch_result_is_dropped(void)
{
    const nd_ai_diag_result_t *last;

    runner = make_runner_with(sizeof(test_arena), 2u);
    TEST_ASSERT_NOT_NULL(runner);
    TEST_ASSERT_EQUAL_INT(ND_AI_OK, nd_ai_load_model(runner));
    TEST_ASSERT_EQUAL_INT(ND_AI_OK, nd_ai_observe(runner, 10u));
    TEST_ASSERT_EQUAL_INT(ND_AI_OK,
                          nd_ai_submit(runner, input, sizeof(input), 0u, 10u));
    (void)nd_ai_step(runner, 1u);
    (void)nd_ai_step(runner, 2u);
    nd_ai_npu_done(runner);
    TEST_ASSERT_EQUAL_INT(ND_AI_OK, nd_ai_observe(runner, 13u));
    TEST_ASSERT_EQUAL_INT(-1, nd_ai_observe(runner, 12u));
    (void)nd_ai_step(runner, 3u);
    TEST_ASSERT_EQUAL_INT(AI_DONE, nd_ai_step(runner, 4u));
    TEST_ASSERT_EQUAL_UINT32(1u, nd_ai_stale_drop_count(runner));
    TEST_ASSERT_EQUAL_UINT32(0u, emit_count);
    last = nd_ai_last_result(runner);
    TEST_ASSERT_NOT_NULL(last);
    TEST_ASSERT_EQUAL_UINT8(0u, last->valid);
    TEST_ASSERT_EQUAL_UINT32(10u, last->obs_epoch);
    TEST_ASSERT_EQUAL_INT(AI_IDLE, nd_ai_step(runner, 5u));
    TEST_ASSERT_EQUAL_INT(ND_AI_ERR_ARGUMENT,
                          nd_ai_submit(runner, input, sizeof(input), 6u, 9u));
}

static void test_brownout_during_power_gate_preempts_step(void)
{
    runner = make_runner(sizeof(test_arena));
    TEST_ASSERT_NOT_NULL(runner);
    start_inference(runner);
    gate_triggers_brownout = 1;
    TEST_ASSERT_EQUAL_INT(AI_DMA_SUBMIT, nd_ai_step(runner, 1u));
    TEST_ASSERT_EQUAL_INT(AI_FAULT, nd_ai_step(runner, 2u));
    TEST_ASSERT_EQUAL_UINT32(1u, emit_count);
    TEST_ASSERT_EQUAL_UINT8(0u, emitted.valid);
    TEST_ASSERT_EQUAL_UINT32(0u, submit_count);
    TEST_ASSERT_EQUAL_INT(0, nd_power_fsm_active(fsm, ND_ACTIVE_NPU));
    TEST_ASSERT_EQUAL_INT(AI_IDLE, nd_ai_step(runner, 3u));
    TEST_ASSERT_EQUAL_UINT32(1u, emit_count);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_async_state_machine_reaches_done);
    RUN_TEST(test_tampered_model_is_rejected);
    RUN_TEST(test_signature_port_rejection_fails_closed);
    RUN_TEST(test_rollback_counter_is_rejected);
    RUN_TEST(test_npu_timeout_fails_safe);
    RUN_TEST(test_low_confidence_is_invalid_not_a_trip);
    RUN_TEST(test_arena_too_small_is_rejected);
    RUN_TEST(test_misaligned_arena_is_rejected);
    RUN_TEST(test_timeout_above_int32_is_rejected);
    RUN_TEST(test_npu_submit_failure_fails_safe);
    RUN_TEST(test_brownout_gates_npu_before_delta_commit);
    RUN_TEST(test_diag_log_keeps_only_valid_advisory_results);
    RUN_TEST(test_stale_done_before_submit_is_ignored);
    RUN_TEST(test_brownout_during_submit_keeps_the_fault);
    RUN_TEST(test_stale_epoch_result_is_dropped);
    RUN_TEST(test_brownout_during_power_gate_preempts_step);
    return UNITY_END();
}
