#include "unity.h"

#include "domains/metering/demand.h"

static nd_demand_storage_t storage;
static uint32_t slides[3];

void setUp(void)
{
    nd_demand_t *demand = nd_demand_init(&storage, NULL);
    TEST_ASSERT_NULL(demand);
}

void tearDown(void) {}

static void run_minute(nd_demand_t *demand, int32_t power)
{
    for (int second = 0; second < 60; second++) {
        nd_demand_on_second(demand, power);
    }
    nd_demand_on_minute(demand);
}

static nd_demand_config_t default_config(void)
{
    nd_demand_config_t config = {3, 1, 3, 0, slides};
    return config;
}

static nd_demand_t *init_default(void)
{
    nd_demand_config_t config = default_config();
    return nd_demand_init(&storage, &config);
}

static void test_init_rejects_invalid_configuration(void)
{
    nd_demand_config_t config = default_config();

    TEST_ASSERT_NULL(nd_demand_init(NULL, &config));
    TEST_ASSERT_NULL(nd_demand_init(&storage, NULL));

    config.max_slide = 0;
    TEST_ASSERT_NULL(nd_demand_init(&storage, &config));

    config = default_config();
    config.sliding = 0;
    TEST_ASSERT_NULL(nd_demand_init(&storage, &config));

    config = default_config();
    config.slide_num = 0;
    TEST_ASSERT_NULL(nd_demand_init(&storage, &config));

    config = default_config();
    config.slide_num = 4;
    TEST_ASSERT_NULL(nd_demand_init(&storage, &config));

    config = default_config();
    config.slide = NULL;
    TEST_ASSERT_NULL(nd_demand_init(&storage, &config));
}

static void test_init_uses_caller_storage_for_backing_slides(void)
{
    nd_demand_t *demand = init_default();

    TEST_ASSERT_NOT_NULL(demand);
    TEST_ASSERT_EQUAL_PTR(nd_demand_of(&storage), demand);

    nd_demand_on_minute(demand);
    TEST_ASSERT_EQUAL_UINT32(0, slides[0]);
}

static void test_demand_ramps_up_over_the_window(void)
{
    nd_demand_t *demand = init_default();

    run_minute(demand, 100);
    TEST_ASSERT_EQUAL_UINT32(33, nd_demand_value(demand));

    run_minute(demand, 100);
    TEST_ASSERT_EQUAL_UINT32(66, nd_demand_value(demand));

    run_minute(demand, 100);
    TEST_ASSERT_EQUAL_UINT32(100, nd_demand_value(demand));

    run_minute(demand, 100);
    TEST_ASSERT_EQUAL_UINT32(100, nd_demand_value(demand));
}

static void test_demand_averages_the_most_recent_slides(void)
{
    nd_demand_t *demand = init_default();

    run_minute(demand, 60);
    TEST_ASSERT_EQUAL_UINT32(20, nd_demand_value(demand));

    run_minute(demand, 120);
    TEST_ASSERT_EQUAL_UINT32(60, nd_demand_value(demand));

    run_minute(demand, 180);
    TEST_ASSERT_EQUAL_UINT32(120, nd_demand_value(demand));
}

/* Fifteen 400 MW slides sum past uint32; the average must stay exact. */
static void test_demand_large_values_do_not_overflow_the_sum(void)
{
    static uint32_t big_slides[15];
    nd_demand_config_t config = {15, 1, 15, 0, big_slides};
    nd_demand_t *demand = nd_demand_init(&storage, &config);

    TEST_ASSERT_NOT_NULL(demand);
    for (int minute = 0; minute < 15; minute++) {
        run_minute(demand, 400000000);
    }
    TEST_ASSERT_EQUAL_UINT32(400000000u, nd_demand_value(demand));
}

/* A 15-minute sliding window sums fifteen 400 MW minute averages past
 * uint32; the accumulated minute must stay 64-bit. */
static void test_sliding_window_sums_past_uint32(void)
{
    uint32_t slide;
    nd_demand_config_t config = {1, 15, 1, 0, &slide};
    nd_demand_t *demand = nd_demand_init(&storage, &config);

    TEST_ASSERT_NOT_NULL(demand);
    for (int minute = 0; minute < 15; minute++) {
        nd_demand_on_second(demand, 400000000);
        nd_demand_on_minute(demand);
    }
    TEST_ASSERT_EQUAL_UINT32(400000000u, nd_demand_value(demand));
}

static void test_negative_power_counts_by_magnitude(void)
{
    nd_demand_t *demand = init_default();

    run_minute(demand, -60);

    TEST_ASSERT_EQUAL_UINT32(20, nd_demand_value(demand));
}

static void test_mode_one_waits_for_a_full_period(void)
{
    nd_demand_config_t config = default_config();
    config.mode = 1;
    nd_demand_t *demand = nd_demand_init(&storage, &config);

    run_minute(demand, 100);
    TEST_ASSERT_EQUAL_UINT32(0, nd_demand_value(demand));

    run_minute(demand, 100);
    TEST_ASSERT_EQUAL_UINT32(0, nd_demand_value(demand));

    run_minute(demand, 100);
    TEST_ASSERT_EQUAL_UINT32(100, nd_demand_value(demand));
}

static void test_snapshot_reset_and_next_period(void)
{
    nd_demand_t *demand = init_default();
    nd_demand_snapshot_t snapshot;

    run_minute(demand, 100);
    TEST_ASSERT_EQUAL_INT(0, nd_demand_snapshot(demand, &snapshot));
    TEST_ASSERT_EQUAL_UINT32(33, snapshot.current_value);
    TEST_ASSERT_EQUAL_UINT32(60, snapshot.period_seconds);
    TEST_ASSERT_EQUAL_UINT16(3, snapshot.periods);

    TEST_ASSERT_EQUAL_INT(0, nd_demand_reset(demand));
    TEST_ASSERT_EQUAL_UINT32(0, nd_demand_value(demand));
    TEST_ASSERT_EQUAL_INT(0, nd_demand_snapshot(demand, &snapshot));
    TEST_ASSERT_EQUAL_UINT32(0, snapshot.current_value);

    TEST_ASSERT_EQUAL_INT(ND_DEMAND_BOTH, nd_demand_next_period(demand));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_init_rejects_invalid_configuration);
    RUN_TEST(test_init_uses_caller_storage_for_backing_slides);
    RUN_TEST(test_demand_ramps_up_over_the_window);
    RUN_TEST(test_demand_averages_the_most_recent_slides);
    RUN_TEST(test_demand_large_values_do_not_overflow_the_sum);
    RUN_TEST(test_sliding_window_sums_past_uint32);
    RUN_TEST(test_negative_power_counts_by_magnitude);
    RUN_TEST(test_mode_one_waits_for_a_full_period);
    RUN_TEST(test_snapshot_reset_and_next_period);
    return UNITY_END();
}
