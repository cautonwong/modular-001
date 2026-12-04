#include "unity.h"

#include "domains/telemetry/events/mac_suspend.h"

void setUp(void) {}
void tearDown(void) {}

typedef struct {
    nd_mac_suspend_state_storage_t storage;
    nd_mac_suspend_state_t *state;
    nd_mac_suspend_state_view_t view;
} fixture_t;

static nd_datetime_t at(uint8_t day, uint8_t hour, uint8_t minute,
                        uint8_t second)
{
    nd_datetime_t now = {
        .second = second,
        .minute = minute,
        .hour = hour,
        .day = day,
        .month = 8,
        .year = 2026,
    };
    return now;
}

static void fixture_init(fixture_t *fixture)
{
    fixture->state = nd_mac_suspend_state_of(&fixture->storage);
    fixture->view = (nd_mac_suspend_state_view_t){0};
    nd_mac_suspend_state_set(fixture->state, &fixture->view);
}

static void fixture_commit(fixture_t *fixture)
{
    nd_mac_suspend_state_set(fixture->state, &fixture->view);
}

static void fixture_read(fixture_t *fixture)
{
    nd_mac_suspend_state_get(fixture->state, &fixture->view);
}

static void test_mac_errors_count_up_to_limit(void)
{
    fixture_t fixture;
    fixture_init(&fixture);
    nd_datetime_t now = at(11, 10, 0, 0);
    uint16_t i;

    for (i = 0; i < 199; i++) {
        nd_mac_suspend_add(fixture.state, 200, &now);
    }
    fixture_read(&fixture);
    TEST_ASSERT_EQUAL_UINT16(199, fixture.view.error_count);
    TEST_ASSERT_EQUAL_UINT8(0, fixture.view.suspended);

    nd_mac_suspend_add(fixture.state, 200, &now);
    fixture_read(&fixture);
    TEST_ASSERT_EQUAL_UINT16(200, fixture.view.error_count);
    TEST_ASSERT_EQUAL_UINT8(1, fixture.view.suspended);
    TEST_ASSERT_EQUAL_UINT8(11, fixture.view.suspend_day);
    TEST_ASSERT_EQUAL_UINT16(2026, fixture.view.suspend_year);

    nd_mac_suspend_add(fixture.state, 200, &now);
    fixture_read(&fixture);
    TEST_ASSERT_EQUAL_UINT16(200, fixture.view.error_count);
}

static void test_mac_rollover_at_midnight_clears_and_reports(void)
{
    fixture_t fixture;
    fixture_init(&fixture);
    nd_datetime_t now = at(11, 0, 0, 0);

    fixture.view.error_count = 7;
    fixture.view.suspended = 1;
    fixture_commit(&fixture);
    TEST_ASSERT_EQUAL_UINT8(1, nd_mac_suspend_step(fixture.state, 200, &now));
    fixture_read(&fixture);
    TEST_ASSERT_EQUAL_UINT16(0, fixture.view.error_count);
    TEST_ASSERT_EQUAL_UINT8(0, fixture.view.suspended);
}

static void test_mac_rollover_on_date_change_clears_and_reports(void)
{
    fixture_t fixture;
    fixture_init(&fixture);
    nd_datetime_t now = at(12, 10, 0, 0);

    fixture.view.error_count = 7;
    fixture.view.last_date_set = 1;
    fixture.view.last_day = 11;
    fixture.view.last_month = 8;
    fixture.view.last_year = 2026;
    fixture_commit(&fixture);
    TEST_ASSERT_EQUAL_UINT8(1, nd_mac_suspend_step(fixture.state, 200, &now));
    fixture_read(&fixture);
    TEST_ASSERT_EQUAL_UINT16(0, fixture.view.error_count);
}

static void test_mac_rollover_on_suspend_date_change_clears(void)
{
    fixture_t fixture;
    fixture_init(&fixture);
    nd_datetime_t now = at(11, 10, 0, 0);

    fixture.view.error_count = 7;
    fixture.view.last_date_set = 1;
    fixture.view.last_day = 11;
    fixture.view.last_month = 8;
    fixture.view.last_year = 2026;
    fixture.view.suspend_date_set = 1;
    fixture.view.suspend_day = 10;
    fixture.view.suspend_month = 8;
    fixture.view.suspend_year = 2026;
    fixture_commit(&fixture);
    TEST_ASSERT_EQUAL_UINT8(0, nd_mac_suspend_step(fixture.state, 200, &now));
    fixture_read(&fixture);
    TEST_ASSERT_EQUAL_UINT16(0, fixture.view.error_count);
    TEST_ASSERT_EQUAL_UINT8(0, fixture.view.suspend_date_set);
}

static void test_mac_same_day_keeps_count_and_suspends_at_limit(void)
{
    fixture_t fixture;
    fixture_init(&fixture);
    nd_datetime_t now = at(11, 10, 0, 0);

    fixture.view.error_count = 200;
    fixture.view.last_date_set = 1;
    fixture.view.last_day = 11;
    fixture.view.last_month = 8;
    fixture.view.last_year = 2026;
    fixture_commit(&fixture);
    TEST_ASSERT_EQUAL_UINT8(0, nd_mac_suspend_step(fixture.state, 200, &now));
    fixture_read(&fixture);
    TEST_ASSERT_EQUAL_UINT16(200, fixture.view.error_count);
    TEST_ASSERT_EQUAL_UINT8(1, fixture.view.suspended);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_mac_errors_count_up_to_limit);
    RUN_TEST(test_mac_rollover_at_midnight_clears_and_reports);
    RUN_TEST(test_mac_rollover_on_date_change_clears_and_reports);
    RUN_TEST(test_mac_rollover_on_suspend_date_change_clears);
    RUN_TEST(test_mac_same_day_keeps_count_and_suspends_at_limit);
    return UNITY_END();
}
