#include "unity.h"

#include "domain/common/clock_value.h"
#include "domain/events/event_record.h"
#include "domain/load_control/disconnect.h"
#include "domain/metering/measurement.h"

void setUp(void) {}
void tearDown(void) {}

static void test_measurement_value_keeps_semantics(void)
{
    nd_measurement_value_t value = {
        .value = -1234,
        .scaler = -2,
        .unit = 0x1B,
        .phase = ND_MEASURE_PHASE_L2,
        .status = 0,
    };

    TEST_ASSERT_EQUAL_INT64(-1234, value.value);
    TEST_ASSERT_EQUAL_INT8(-2, value.scaler);
    TEST_ASSERT_EQUAL_UINT8(ND_MEASURE_PHASE_L2, value.phase);
}

static void test_event_record_is_domain_only(void)
{
    nd_event_record_t event = {
        .kind = ND_EVENT_OVER_CURRENT,
        .time = {.year = 2026, .month = 11, .day = 11},
        .source = 1,
        .severity = 2,
        .duration_seconds = 5,
        .value = 123,
    };

    TEST_ASSERT_EQUAL_INT(ND_EVENT_OVER_CURRENT, event.kind);
    TEST_ASSERT_EQUAL_UINT32(5, event.duration_seconds);
    TEST_ASSERT_EQUAL_INT32(123, event.value);
}

static void test_clock_and_disconnect_contracts(void)
{
    nd_clock_value_t clock = {
        .time = {.year = 2026, .month = 11, .day = 11},
        .hundredths = 25,
        .deviation = 60,
        .status = 0,
    };
    nd_disconnect_snapshot_t disconnect = {
        .control_state = ND_DISCONNECT_CONNECTED,
        .output_state = 1,
        .control_mode = 2,
        .last_trigger = ND_DISCONNECT_REMOTE_RECONNECT,
    };

    TEST_ASSERT_EQUAL_UINT8(25, clock.hundredths);
    TEST_ASSERT_EQUAL_INT16(60, clock.deviation);
    TEST_ASSERT_EQUAL_INT(ND_DISCONNECT_CONNECTED, disconnect.control_state);
    TEST_ASSERT_EQUAL_UINT8(1, disconnect.output_state);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_measurement_value_keeps_semantics);
    RUN_TEST(test_event_record_is_domain_only);
    RUN_TEST(test_clock_and_disconnect_contracts);
    return UNITY_END();
}
