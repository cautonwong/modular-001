#include "unity.h"

#include <string.h>

#include "targets/metering/idis_single/app/app_core.h"

static uint32_t raw_counter;
static int capture_calls;
static int capture_result = 1;

uint32_t nd_v85xxp_lptim_raw(void)
{
    return raw_counter;
}

int nd_v85xxp_lptim_is_lse(void)
{
    return 1;
}

static int capture_stub(void)
{
    capture_calls++;
    return capture_result;
}

void setUp(void)
{
    raw_counter = 0u;
    capture_calls = 0;
    capture_result = 1;
}

void tearDown(void) {}

static void test_tick_updates_timebase_and_posts_one_event(void)
{
    nd_app_core_t core;

    memset(&core, 0, sizeof(core));
    app_core_init(&core);
    TEST_ASSERT_EQUAL_UINT32(0u, app_core_now_ms(&core));

    raw_counter = 32768u;
    app_core_tick_from_isr(&core);
    TEST_ASSERT_EQUAL_UINT32(1000u, app_core_now_ms(&core));
    TEST_ASSERT_EQUAL_INT(0, app_core_rings_empty(&core));

    TEST_ASSERT_EQUAL_INT(1, app_poll_once(&core));
    TEST_ASSERT_EQUAL_INT(1, app_core_rings_empty(&core));
}

static void test_brownout_event_invokes_capture_once_while_pending(void)
{
    nd_app_core_t core;

    memset(&core, 0, sizeof(core));
    app_core_init(&core);
    app_core_set_brownout_capture(&core, capture_stub);

    TEST_ASSERT_EQUAL_INT(0, app_core_post_from_isr(&core, EVT_BROWNOUT, 0u));
    TEST_ASSERT_EQUAL_INT(1, app_poll_once(&core));
    TEST_ASSERT_EQUAL_INT(1, capture_calls);
    TEST_ASSERT_EQUAL_INT(ND_POWER_BROWNOUT_SAVING,
                          nd_power_fsm_state(app_core_power(&core)));
    TEST_ASSERT_EQUAL_INT(0, app_core_can_sleep(&core));

    TEST_ASSERT_EQUAL_INT(0, app_core_post_from_isr(&core, EVT_BROWNOUT, 0u));
    TEST_ASSERT_EQUAL_INT(1, app_poll_once(&core));
    TEST_ASSERT_EQUAL_INT(1, capture_calls);
}

static void test_brownout_capture_failure_clears_delta_pending(void)
{
    nd_app_core_t core;
    nd_power_event_t restored = {.kind = ND_POWER_EVENT_AC_RESTORED};

    memset(&core, 0, sizeof(core));
    app_core_init(&core);
    capture_result = 0;
    app_core_set_brownout_capture(&core, capture_stub);

    TEST_ASSERT_EQUAL_INT(0, app_core_post_from_isr(&core, EVT_BROWNOUT, 0u));
    TEST_ASSERT_EQUAL_INT(1, app_poll_once(&core));
    TEST_ASSERT_EQUAL_INT(1, capture_calls);
    TEST_ASSERT_EQUAL_UINT32(0u, nd_power_fsm_dispatch(
        app_core_power(&core), &restored, app_core_rings_empty(&core)));
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_FULL,
                          nd_power_fsm_state(app_core_power(&core)));
    TEST_ASSERT_EQUAL_INT(1, app_core_can_sleep(&core));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_tick_updates_timebase_and_posts_one_event);
    RUN_TEST(test_brownout_event_invokes_capture_once_while_pending);
    RUN_TEST(test_brownout_capture_failure_clears_delta_pending);
    return UNITY_END();
}
