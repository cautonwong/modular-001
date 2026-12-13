#include "unity.h"

#include "domains/telemetry/events/power_failure.h"

void setUp(void) {}

void tearDown(void) {}


static nd_power_failure_state_view_t power_view(
    const nd_power_failure_state_t *state)
{
    nd_power_failure_state_view_t view;
    nd_power_failure_state_get(state, &view);
    return view;
}

static void test_long_and_short_outages(void)
{
    static nd_power_failure_state_storage_t storage;
    nd_power_failure_state_t *state = nd_power_failure_state_of(&storage);
    nd_power_failure_init(state, 60);
    nd_datetime_t off = {.year = 2026, .month = 11, .day = 11,
                         .hour = 10, .minute = 0, .second = 0};
    nd_datetime_t on = {.year = 2026, .month = 11, .day = 11,
                        .hour = 10, .minute = 1, .second = 5};
    TEST_ASSERT_EQUAL_INT(0, nd_power_failure_off(state, &off));
    TEST_ASSERT_EQUAL_UINT32(65, nd_power_failure_on(state, &on));
    TEST_ASSERT_EQUAL_UINT16(1, power_view(state).count);
    TEST_ASSERT_EQUAL_UINT16(1, power_view(state).long_count);
    TEST_ASSERT_EQUAL_UINT32(65, power_view(state).last_duration);
    TEST_ASSERT_EQUAL_UINT8(0, power_view(state).active);

    off.hour = 11;
    off.minute = 0;
    off.second = 0;
    on.hour = 11;
    on.minute = 0;
    on.second = 10;
    TEST_ASSERT_EQUAL_INT(0, nd_power_failure_off(state, &off));
    TEST_ASSERT_EQUAL_UINT32(10, nd_power_failure_on(state, &on));
    TEST_ASSERT_EQUAL_UINT16(2, power_view(state).count);
    TEST_ASSERT_EQUAL_UINT16(1, power_view(state).long_count);
}

static void test_duplicate_off_keeps_first_time(void)
{
    static nd_power_failure_state_storage_t storage;
    nd_power_failure_state_t *state = nd_power_failure_state_of(&storage);
    nd_power_failure_init(state, 10);
    nd_datetime_t off = {.year = 2026, .month = 11, .day = 11,
                         .hour = 8, .minute = 0, .second = 0};
    nd_datetime_t later = off;
    later.second = 30;
    nd_datetime_t on = off;
    on.minute = 1;
    TEST_ASSERT_EQUAL_INT(0, nd_power_failure_off(state, &off));
    TEST_ASSERT_EQUAL_INT(0, nd_power_failure_off(state, &later));
    TEST_ASSERT_EQUAL_UINT32(60, nd_power_failure_on(state, &on));
    TEST_ASSERT_EQUAL_UINT16(1, power_view(state).long_count);
}

/* An outage across the 2099/2100 boundary reports the real 120 seconds. */
static void test_outage_across_the_century_boundary(void)
{
    static nd_power_failure_state_storage_t storage;
    nd_power_failure_state_t *state = nd_power_failure_state_of(&storage);
    nd_power_failure_init(state, 60);
    nd_datetime_t off = {.year = 2099, .month = 12, .day = 31,
                         .hour = 23, .minute = 59, .second = 0};
    nd_datetime_t on = {.year = 2100, .month = 1, .day = 1,
                        .hour = 0, .minute = 1, .second = 0};

    TEST_ASSERT_EQUAL_INT(0, nd_power_failure_off(state, &off));
    TEST_ASSERT_EQUAL_UINT32(120, nd_power_failure_on(state, &on));
    TEST_ASSERT_EQUAL_UINT32(120, power_view(state).last_duration);
    TEST_ASSERT_EQUAL_UINT16(1, power_view(state).long_count);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_long_and_short_outages);
    RUN_TEST(test_duplicate_off_keeps_first_time);
    RUN_TEST(test_outage_across_the_century_boundary);
    return UNITY_END();
}
