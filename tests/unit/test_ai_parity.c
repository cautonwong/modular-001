#include "unity.h"

#include <stdint.h>
#include <string.h>

#include "components/ai/runner/ai.h"
#include "components/ai/runner/model.h"
#include "infra/drivers/npu/virtual_npu/virtual.h"
#include "support/ai_model_fixture.h"

#define PARITY_ARENA_BYTES 256u
#define PARITY_INPUT_BYTES 64u
#define PARITY_OUTPUT_BYTES 4u

typedef struct {
    nd_ai_runner_t *runner;
    uint8_t *arena;
    uint32_t input_offset;
    uint32_t input_bytes;
    uint32_t output_offset;
    uint32_t output_bytes;
    const uint8_t *weights;
    uint32_t weights_bytes;
    nd_npu_virtual_t *npu;
    nd_ai_diag_result_t emitted;
    uint32_t emit_count;
} parity_ctx_t;

static int parity_hold(void *ctx)
{
    (void)ctx;
    return 0;
}

static int parity_release(void *ctx)
{
    (void)ctx;
    return 0;
}

static int parity_gate(void *ctx, int on)
{
    parity_ctx_t *parity = (parity_ctx_t *)ctx;

    nd_npu_virtual_power_gate(parity->npu, on);
    return 0;
}

static int parity_submit(void *ctx, const uint8_t *weights,
                         uint32_t weights_bytes, uint32_t input_offset,
                         uint32_t input_bytes, uint32_t output_offset,
                         uint32_t output_bytes)
{
    parity_ctx_t *parity = (parity_ctx_t *)ctx;

    parity->weights = weights;
    parity->weights_bytes = weights_bytes;
    parity->input_offset = input_offset;
    parity->input_bytes = input_bytes;
    parity->output_offset = output_offset;
    parity->output_bytes = output_bytes;
    return nd_npu_virtual_submit(parity->npu, weights, weights_bytes,
                                 input_offset, input_bytes, output_offset,
                                 output_bytes);
}

static void parity_npu_done(void *ctx)
{
    parity_ctx_t *parity = (parity_ctx_t *)ctx;

    nd_ai_npu_done(parity->runner);
}

static void parity_emit(void *ctx, const nd_ai_diag_result_t *result)
{
    parity_ctx_t *parity = (parity_ctx_t *)ctx;

    parity->emitted = *result;
    parity->emit_count++;
}

/* Independent reference arithmetic over the committed model weights:
 * magnitude = sum(abs(int8 input)); each logit = clamp((mag * weight)/256).
 * The expected arrays below came from the same formula evaluated outside
 * the MCU implementation, so a drift in either side fails the comparison. */
static uint32_t reference_magnitude(const int8_t input[PARITY_INPUT_BYTES])
{
    uint32_t total = 0u;
    uint32_t index;

    for (index = 0u; index < PARITY_INPUT_BYTES; index++) {
        uint32_t sample = (uint32_t)(int32_t)input[index];
        total += input[index] < 0 ? (uint32_t)(0u - sample) : sample;
    }
    return total;
}

static int8_t saturate_logit(uint32_t magnitude, int8_t scale)
{
    int32_t product = (int32_t)magnitude * (int32_t)scale;
    int32_t value = product >= 0 ? product / 256 : -((-product) / 256);

    if (value > 127) {
        value = 127;
    } else if (value < -128) {
        value = -128;
    }
    return (int8_t)value;
}

static void check_vector_parity(const int8_t input[PARITY_INPUT_BYTES],
                                const int8_t expected[PARITY_OUTPUT_BYTES],
                                uint16_t expected_label,
                                int16_t expected_confidence, uint8_t valid)
{
    nd_ai_runner_storage_t runner_storage;
    nd_npu_virtual_storage_t npu_storage;
    nd_ai_runner_t *runner;
    nd_npu_virtual_t *npu;
    parity_ctx_t parity;
    nd_ai_config_t config;
    nd_npu_virtual_config_t npu_config;
    nd_ai_npu_port_t npu_port;
    nd_ai_power_port_t power_port = {
        .ctx = NULL,
        .hold = parity_hold,
        .release = parity_release,
    };
    uint8_t arena[PARITY_ARENA_BYTES] __attribute__((aligned(ND_AI_ARENA_ALIGN)));
    uint8_t input_bytes[PARITY_INPUT_BYTES];
    int8_t expected_outputs[PARITY_OUTPUT_BYTES];
    uint32_t index;

    memset(&parity, 0, sizeof(parity));
    memset(arena, 0, sizeof(arena));
    for (index = 0u; index < PARITY_INPUT_BYTES; index++) {
        input_bytes[index] = (uint8_t)input[index];
    }
    for (index = 0u; index < PARITY_OUTPUT_BYTES; index++) {
        expected_outputs[index] = saturate_logit(
            reference_magnitude(input),
            (int8_t)arc_diag_model_asset[192u + index]);
        TEST_ASSERT_EQUAL_INT8(expected[index], expected_outputs[index]);
    }

    npu_config.arena = arena;
    npu_config.arena_bytes = (uint32_t)sizeof(arena);
    npu_config.done = parity_npu_done;
    npu_config.done_ctx = &parity;
    npu = nd_npu_virtual_init(&npu_storage, &npu_config);
    TEST_ASSERT_NOT_NULL(npu);
    parity.npu = npu;

    npu_port.ctx = &parity;
    npu_port.submit = parity_submit;
    npu_port.power_gate = parity_gate;
    memset(&config, 0, sizeof(config));
    config.model.bytes = arc_diag_model_asset;
    config.model.length = ai_test_model_size();
    config.expected_schema_sha256 = ai_test_expected_schema();
    config.rollback_counter = 3u;
    config.verify = ai_test_verify_port();
    config.arena = arena;
    config.arena_bytes = sizeof(arena);
    config.npu = &npu_port;
    config.power = &power_port;
    config.emit = parity_emit;
    config.emit_ctx = &parity;
    config.timeout_ms = 20u;
    runner = nd_ai_init(&runner_storage, &config);
    TEST_ASSERT_NOT_NULL(runner);
    parity.runner = runner;
    TEST_ASSERT_EQUAL_INT(ND_AI_OK, nd_ai_load_model(runner));
    TEST_ASSERT_EQUAL_INT(ND_AI_OK,
                          nd_ai_submit(runner, input_bytes,
                                       sizeof(input_bytes), 0u, 7u));
    TEST_ASSERT_EQUAL_INT(AI_DMA_SUBMIT, nd_ai_step(runner, 1u));
    TEST_ASSERT_EQUAL_INT(AI_WAIT_NPU_IRQ, nd_ai_step(runner, 2u));
    /* The virtual NPU completes on its own step and posts the done latch. */
    TEST_ASSERT_EQUAL_INT(1, nd_npu_virtual_step(npu));
    TEST_ASSERT_EQUAL_INT(AI_POSTPROCESS, nd_ai_step(runner, 3u));
    TEST_ASSERT_EQUAL_INT(AI_DONE, nd_ai_step(runner, 4u));
    TEST_ASSERT_EQUAL_UINT32(1u, parity.emit_count);
    TEST_ASSERT_EQUAL_UINT8(valid, parity.emitted.valid);
    TEST_ASSERT_EQUAL_UINT16(expected_label, parity.emitted.label);
    TEST_ASSERT_EQUAL_INT16(expected_confidence,
                            parity.emitted.confidence_q15);
    TEST_ASSERT_EQUAL_UINT32(7u, parity.emitted.obs_epoch);
    for (index = 0u; index < PARITY_OUTPUT_BYTES; index++) {
        TEST_ASSERT_EQUAL_INT8(expected_outputs[index],
                               (int8_t)arena[64u + index]);
        TEST_ASSERT_EQUAL_INT8(expected_outputs[index],
                               (int8_t)(int32_t)expected[index]);
    }
    TEST_ASSERT_EQUAL_INT(AI_IDLE, nd_ai_step(runner, 5u));
}

void setUp(void) {}
void tearDown(void) {}

static void test_reference_parity_zero_vector(void)
{
    static const int8_t input[PARITY_INPUT_BYTES] = {0};
    static const int8_t expected[PARITY_OUTPUT_BYTES] = {0, 0, 0, 0};

    check_vector_parity(input, expected, 0u, 16447, 1u);
}

static void test_reference_parity_ones_vector(void)
{
    int8_t input[PARITY_INPUT_BYTES];
    static const int8_t expected[PARITY_OUTPUT_BYTES] = {4, -2, 6, -4};
    uint32_t index;

    for (index = 0u; index < PARITY_INPUT_BYTES; index++) {
        input[index] = 1;
    }
    check_vector_parity(input, expected, 2u, 17218, 1u);
}

static void test_reference_parity_ramp_vector(void)
{
    int8_t input[PARITY_INPUT_BYTES];
    static const int8_t expected[PARITY_OUTPUT_BYTES] = {127, -128, 127, -128};
    uint32_t index;

    for (index = 0u; index < PARITY_INPUT_BYTES; index++) {
        input[index] = (int8_t)((uint8_t)(index * 3u));
    }
    check_vector_parity(input, expected, 0u, 32767, 1u);
}

static void test_reference_parity_alternating_vector(void)
{
    int8_t input[PARITY_INPUT_BYTES];
    static const int8_t expected[PARITY_OUTPUT_BYTES] = {24, -12, 36, -24};
    uint32_t index;

    for (index = 0u; index < PARITY_INPUT_BYTES; index++) {
        input[index] = index < 32u ? 5 : -7;
    }
    check_vector_parity(input, expected, 2u, 21073, 1u);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_reference_parity_zero_vector);
    RUN_TEST(test_reference_parity_ones_vector);
    RUN_TEST(test_reference_parity_ramp_vector);
    RUN_TEST(test_reference_parity_alternating_vector);
    return UNITY_END();
}
