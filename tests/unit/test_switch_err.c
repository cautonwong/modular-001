#include "unity.h"

#include "domains/telemetry/events/switch_err.h"

void setUp(void) {}
void tearDown(void) {}

static nd_switch_err_state_view_t state_view_of(
    const nd_switch_err_state_t *state)
{
    nd_switch_err_state_view_t view;
    nd_switch_err_state_get(state, &view);
    return view;
}

static void set_active(nd_switch_err_state_t *state, uint8_t active)
{
    nd_switch_err_state_view_t view = state_view_of(state);
    view.active = active;
    nd_switch_err_state_set(state, &view);
}

static void set_duration(nd_switch_err_state_t *state, uint8_t duration)
{
    nd_switch_err_state_view_t view = state_view_of(state);
    view.duration = duration;
    nd_switch_err_state_set(state, &view);
}

static nd_switch_err_state_t *fresh_state(
    nd_switch_err_state_storage_t *storage)
{
    nd_switch_err_state_t *state = nd_switch_err_state_of(storage);
    nd_switch_err_state_view_t zero = {0};
    nd_switch_err_state_set(state, &zero);
    return state;
}

static void test_switch_error_starts_after_debounce(void)
{
    nd_switch_err_state_storage_t storage = {0};
    nd_switch_err_state_t *state = fresh_state(&storage);
    uint8_t i;

    for (i = 0; i < 3; i++) {
        TEST_ASSERT_EQUAL_INT(ND_EVENT_NONE,
                              nd_switch_err_step(state, 3, 1, 0));
    }
    TEST_ASSERT_EQUAL_INT(ND_EVENT_STARTED,
                          nd_switch_err_step(state, 3, 1, 0));
    TEST_ASSERT_EQUAL_UINT8(1, state_view_of(state).active);
    TEST_ASSERT_EQUAL_UINT32(1, state_view_of(state).accumulated_seconds);
}

static void test_switch_error_hold_accumulates_without_transition(void)
{
    nd_switch_err_state_storage_t storage = {0};
    nd_switch_err_state_t *state = fresh_state(&storage);

    set_active(state, 1);
    TEST_ASSERT_EQUAL_INT(ND_EVENT_NONE,
                          nd_switch_err_step(state, 3, 1, 1));
    TEST_ASSERT_EQUAL_UINT32(1, state_view_of(state).accumulated_seconds);
    TEST_ASSERT_EQUAL_UINT8(1, state_view_of(state).active);
}

static void test_switch_error_hold_ignores_inactive_state(void)
{
    nd_switch_err_state_storage_t storage = {0};
    nd_switch_err_state_t *state = fresh_state(&storage);

    TEST_ASSERT_EQUAL_INT(ND_EVENT_NONE,
                          nd_switch_err_step(state, 3, 1, 1));
    TEST_ASSERT_EQUAL_UINT32(0, state_view_of(state).accumulated_seconds);
    TEST_ASSERT_EQUAL_UINT8(0, state_view_of(state).active);
}

static void test_switch_error_clears_while_held(void)
{
    nd_switch_err_state_storage_t storage = {0};
    nd_switch_err_state_t *state = fresh_state(&storage);
    uint8_t i;

    set_active(state, 1);
    set_duration(state, 3);
    for (i = 0; i < 3; i++) {
        TEST_ASSERT_EQUAL_INT(ND_EVENT_NONE,
                              nd_switch_err_step(state, 3, 0, 1));
    }
    TEST_ASSERT_EQUAL_INT(ND_EVENT_ENDED,
                          nd_switch_err_step(state, 3, 0, 1));
    TEST_ASSERT_EQUAL_UINT8(0, state_view_of(state).active);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_switch_error_starts_after_debounce);
    RUN_TEST(test_switch_error_hold_accumulates_without_transition);
    RUN_TEST(test_switch_error_hold_ignores_inactive_state);
    RUN_TEST(test_switch_error_clears_while_held);
    return UNITY_END();
}
