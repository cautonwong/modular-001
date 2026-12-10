#include "unity.h"

#include <string.h>

#include "domains/telemetry/events/generic.h"

static nd_generic_event_state_storage_t storage;
static nd_generic_event_state_t *state;

static nd_generic_event_view_t state_view(void)
{
    nd_generic_event_view_t view;
    nd_generic_event_get(state, &view);
    return view;
}

void setUp(void)
{
    state = nd_generic_event_state_of(&storage);
    nd_generic_event_view_t view = {0};
    nd_generic_event_set(state, &view);
}

void tearDown(void) {}

static void test_generic_event_starts_and_ends(void)
{
    TEST_ASSERT_EQUAL_INT(ND_EVENT_NONE, nd_generic_event_step(state, 1, 1));
    TEST_ASSERT_EQUAL_INT(ND_EVENT_STARTED, nd_generic_event_step(state, 1, 1));
    TEST_ASSERT_EQUAL_UINT8(1, state_view().active);
    TEST_ASSERT_EQUAL_UINT32(1, state_view().accumulated_seconds);

    TEST_ASSERT_EQUAL_INT(ND_EVENT_NONE, nd_generic_event_step(state, 1, 0));
    TEST_ASSERT_EQUAL_INT(ND_EVENT_ENDED, nd_generic_event_step(state, 1, 0));
    TEST_ASSERT_EQUAL_UINT8(0, state_view().active);
}

static void test_inactive_condition_never_starts(void)
{
    for (int step = 0; step < 5; step++) {
        TEST_ASSERT_EQUAL_INT(ND_EVENT_NONE, nd_generic_event_step(state, 2, 0));
    }
    TEST_ASSERT_EQUAL_UINT8(0, state_view().active);
    TEST_ASSERT_EQUAL_UINT32(0, state_view().accumulated_seconds);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_generic_event_starts_and_ends);
    RUN_TEST(test_inactive_condition_never_starts);
    return UNITY_END();
}
