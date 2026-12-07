#include "unity.h"

#include <string.h>

#include "domains/common/rtc_event.h"
#include "infra/drivers/npu/virtual_npu/virtual.h"

static nd_npu_virtual_storage_t npu_storage;
static nd_npu_virtual_t *npu;
static uint8_t npu_arena[128] __attribute__((aligned(16)));
static uint8_t npu_weights[32];
static nd_rtc_events_storage_t events_storage;
static nd_rtc_events_t *events;
static uint32_t irq_count;

static void npu_done_irq(void *ctx)
{
    nd_rtc_events_t *ring = (nd_rtc_events_t *)ctx;

    irq_count++;
    TEST_ASSERT_EQUAL_INT(0, nd_rtc_post(ring, EVT_NPU_DONE, 0u));
}

static void submit_default(void)
{
    TEST_ASSERT_EQUAL_INT(
        0, nd_npu_virtual_submit(npu, npu_weights, sizeof(npu_weights), 0u,
                                 64u, 64u, 4u));
}

void setUp(void)
{
    nd_npu_virtual_config_t config;

    memset(&npu_storage, 0, sizeof(npu_storage));
    memset(npu_arena, 0, sizeof(npu_arena));
    memset(npu_weights, 0x20, sizeof(npu_weights));
    events = nd_rtc_events_init(&events_storage, ND_RTC_P0_CAPACITY,
                                ND_RTC_P1_CAPACITY, ND_RTC_P2_CAPACITY);
    irq_count = 0u;
    memset(&config, 0, sizeof(config));
    config.arena = npu_arena;
    config.arena_bytes = sizeof(npu_arena);
    config.done = npu_done_irq;
    config.done_ctx = events;
    npu = nd_npu_virtual_init(&npu_storage, &config);
    TEST_ASSERT_NOT_NULL(npu);
    nd_npu_virtual_power_gate(npu, 1);
}

void tearDown(void)
{
}

static void test_completion_posts_evt_npu_done(void)
{
    nd_rtc_event_t event;

    TEST_ASSERT_EQUAL_INT(1, nd_npu_virtual_powered(npu));
    submit_default();
    TEST_ASSERT_EQUAL_INT(1, nd_npu_virtual_busy(npu));
    TEST_ASSERT_EQUAL_INT(1, nd_npu_virtual_step(npu));
    TEST_ASSERT_EQUAL_UINT32(1u, irq_count);
    TEST_ASSERT_EQUAL_INT(0, nd_npu_virtual_busy(npu));
    TEST_ASSERT_EQUAL_INT(1, nd_rtc_fetch(events, &event));
    TEST_ASSERT_EQUAL_UINT32(EVT_NPU_DONE, event.type);
}

static void test_power_gate_cancels_in_flight_inference(void)
{
    nd_rtc_event_t event;

    submit_default();
    nd_npu_virtual_power_gate(npu, 0);
    TEST_ASSERT_EQUAL_INT(0, nd_npu_virtual_powered(npu));
    TEST_ASSERT_EQUAL_INT(0, nd_npu_virtual_busy(npu));
    TEST_ASSERT_EQUAL_INT(0, nd_npu_virtual_step(npu));
    TEST_ASSERT_EQUAL_UINT32(0u, irq_count);
    TEST_ASSERT_EQUAL_INT(0, nd_rtc_fetch(events, &event));
}

static void test_submit_requires_power_and_bounds(void)
{
    nd_npu_virtual_power_gate(npu, 0);
    TEST_ASSERT_EQUAL_INT(
        -1, nd_npu_virtual_submit(npu, npu_weights, sizeof(npu_weights), 0u,
                                  64u, 64u, 4u));
    nd_npu_virtual_power_gate(npu, 1);
    TEST_ASSERT_EQUAL_INT(
        -1, nd_npu_virtual_submit(npu, npu_weights, sizeof(npu_weights), 0u,
                                  64u, 120u, 16u));
    TEST_ASSERT_EQUAL_INT(
        -1, nd_npu_virtual_submit(npu, npu_weights, sizeof(npu_weights), 0u,
                                  64u, 32u, 4u));
    TEST_ASSERT_EQUAL_INT(
        -1, nd_npu_virtual_submit(npu, NULL, 4u, 0u, 64u, 64u, 4u));
}

static void test_infer_writes_logits_from_model_input(void)
{
    uint32_t index;
    int nonzero = 0;

    memset(npu_arena, 1, 64u);
    submit_default();
    TEST_ASSERT_EQUAL_INT(1, nd_npu_virtual_step(npu));
    for (index = 0u; index < 4u; index++) {
        if (npu_arena[64u + index] != 0u) {
            nonzero = 1;
        }
    }
    TEST_ASSERT_EQUAL_INT(1, nonzero);
    TEST_ASSERT_EQUAL_INT(
        0, nd_npu_virtual_submit(npu, npu_weights, sizeof(npu_weights), 0u,
                                 64u, 64u, 4u));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_completion_posts_evt_npu_done);
    RUN_TEST(test_power_gate_cancels_in_flight_inference);
    RUN_TEST(test_submit_requires_power_and_bounds);
    RUN_TEST(test_infer_writes_logits_from_model_input);
    return UNITY_END();
}
