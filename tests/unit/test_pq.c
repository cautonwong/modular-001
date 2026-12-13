#include "unity.h"

#include "domains/telemetry/events/pq.h"

static nd_pq_state_storage_t storage;
static nd_pq_state_t *state;
static nd_event_record_t events[4];

void setUp(void)
{
    nd_pq_config_t config = {
        .voltage_sag = 2000,
        .voltage_swell = 2500,
        .frequency_min = 4900,
        .frequency_max = 5100,
        .unbalance_permille = 50,
        .debounce_seconds = 2,
        .phase_count = 3,
    };
    state = nd_pq_state_of(&storage);
    nd_pq_init(state, &config);
}

void tearDown(void) {}

static nd_measurement_value_t value(int64_t v)
{
    return (nd_measurement_value_t){.value = v, .scaler = -1,
                                    .unit = ND_MEASUREMENT_UNIT_VOLT};
}

static void test_sag_needs_debounce(void)
{
    nd_pq_config_t config = nd_pq_config_get(state);
    config.unbalance_permille = 0;
    nd_pq_config_set(state, &config);
    nd_measurement_value_t voltage[3] = {value(1900), value(2300), value(2300)};
    nd_datetime_t now = {.year = 2026, .month = 11, .day = 11};
    TEST_ASSERT_EQUAL_UINT8(0, nd_pq_on_second(state, voltage, NULL, &now,
                                                events, 4));
    TEST_ASSERT_EQUAL_UINT8(1, nd_pq_on_second(state, voltage, NULL, &now,
                                                events, 4));
    TEST_ASSERT_EQUAL_UINT8(ND_EVENT_VOLTAGE_SAG, events[0].kind);
    TEST_ASSERT_EQUAL_UINT8(1, events[0].source);
    TEST_ASSERT_EQUAL_INT32(1900, events[0].value);
}

static void test_frequency_and_unbalance(void)
{
    nd_measurement_value_t voltage[3] = {value(2300), value(2000), value(2100)};
    nd_measurement_value_t frequency = value(4800);
    nd_datetime_t now = {.year = 2026, .month = 11, .day = 11};
    TEST_ASSERT_EQUAL_UINT8(0, nd_pq_on_second(state, voltage, &frequency,
                                                &now, events, 4));
    TEST_ASSERT_EQUAL_UINT8(2, nd_pq_on_second(state, voltage, &frequency,
                                                &now, events, 4));
    TEST_ASSERT_EQUAL_UINT8(ND_EVENT_FREQUENCY_LOW, events[0].kind);
    TEST_ASSERT_EQUAL_UINT8(ND_EVENT_VOLTAGE_UNBALANCE, events[1].kind);
}

static void test_phase_count_above_three_is_clamped(void)
{
    nd_pq_config_t config = nd_pq_config_get(state);
    nd_measurement_value_t voltage[3] = {value(2300), value(2300), value(2300)};
    nd_datetime_t now = {.year = 2026, .month = 11, .day = 11};

    config.phase_count = 4;
    nd_pq_config_set(state, &config);
    /* The caller owns exactly three phases; a count of four must not read
     * voltage[3]. */
    TEST_ASSERT_EQUAL_UINT8(0, nd_pq_on_second(state, voltage, NULL, &now,
                                                events, 4));
}

static void test_unbalance_uses_64bit_math(void)
{
    nd_pq_config_t config = {
        .unbalance_permille = 50,
        .debounce_seconds = 2,
        .phase_count = 3,
    };
    nd_measurement_value_t voltage[3] = {value(5000000), value(1000000),
                                         value(1000000)};
    nd_datetime_t now = {.year = 2026, .month = 11, .day = 11};

    nd_pq_config_set(state, &config);
    TEST_ASSERT_EQUAL_UINT8(0, nd_pq_on_second(state, voltage, NULL, &now,
                                                events, 4));
    TEST_ASSERT_EQUAL_UINT8(1, nd_pq_on_second(state, voltage, NULL, &now,
                                                events, 4));
    TEST_ASSERT_EQUAL_UINT8(ND_EVENT_VOLTAGE_UNBALANCE, events[0].kind);
    /* 2,666,667 * 1000 / 2,333,333 = 1142; the int32 product overflows. */
    TEST_ASSERT_EQUAL_INT32(1142, events[0].value);
}

/* A ratio above INT32_MAX must not wrap negative and drop the event. */
static void test_unbalance_above_int32_range_is_emitted(void)
{
    nd_pq_config_t config = {
        .unbalance_permille = 50,
        .debounce_seconds = 1,
        .phase_count = 3,
    };
    nd_measurement_value_t voltage[3] = {value(2300000), value(-1150000),
                                         value(-1149997)};
    nd_datetime_t now = {.year = 2026, .month = 12, .day = 8};

    nd_pq_config_set(state, &config);
    TEST_ASSERT_EQUAL_UINT8(1, nd_pq_on_second(state, voltage, NULL, &now,
                                                events, 4));
    TEST_ASSERT_EQUAL_UINT8(ND_EVENT_VOLTAGE_UNBALANCE, events[0].kind);
}

/* A negative average compares by magnitude and keeps a positive permille. */
static void test_unbalance_negative_average_is_emitted(void)
{
    nd_pq_config_t config = {
        .unbalance_permille = 50,
        .debounce_seconds = 1,
        .phase_count = 3,
    };
    nd_measurement_value_t voltage[3] = {value(-230000), value(-230000),
                                         value(-100000)};
    nd_datetime_t now = {.year = 2026, .month = 12, .day = 8};

    nd_pq_config_set(state, &config);
    TEST_ASSERT_EQUAL_UINT8(1, nd_pq_on_second(state, voltage, NULL, &now,
                                                events, 4));
    TEST_ASSERT_EQUAL_UINT8(ND_EVENT_VOLTAGE_UNBALANCE, events[0].kind);
    TEST_ASSERT_EQUAL_INT32(464, events[0].value);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_sag_needs_debounce);
    RUN_TEST(test_frequency_and_unbalance);
    RUN_TEST(test_phase_count_above_three_is_clamped);
    RUN_TEST(test_unbalance_uses_64bit_math);
    RUN_TEST(test_unbalance_above_int32_range_is_emitted);
    RUN_TEST(test_unbalance_negative_average_is_emitted);
    return UNITY_END();
}
