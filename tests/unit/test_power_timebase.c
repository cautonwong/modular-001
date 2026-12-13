#include "unity.h"

#include "domains/common/clock_timebase.h"
#include "domains/common/power_fsm.h"

static nd_power_fsm_storage_t fsm_storage;
static nd_power_fsm_t *fsm;
static nd_timebase_storage_t timebase_storage;

void setUp(void) {}
void tearDown(void) {}

static nd_power_effects_t dispatch(nd_power_event_kind_t kind, uint32_t value,
                                   int rings_empty)
{
    nd_power_event_t event = {.kind = kind, .value = value};

    return nd_power_fsm_dispatch(fsm, &event, rings_empty);
}

static void test_initial_state_is_run_full(void)
{
    fsm = nd_power_fsm_init(&fsm_storage);
    TEST_ASSERT_NOT_NULL(fsm);
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_FULL, nd_power_fsm_state(fsm));
    TEST_ASSERT_EQUAL_UINT32(0u, nd_power_fsm_mask(fsm));
    TEST_ASSERT_EQUAL_UINT32(0u, nd_power_fsm_wakeup_reasons(fsm));
    TEST_ASSERT_EQUAL_INT(1, nd_power_fsm_sleep_allowed(fsm, 1));
}

static void test_ac_events_select_profiles(void)
{
    fsm = nd_power_fsm_init(&fsm_storage);
    TEST_ASSERT_NOT_NULL(fsm);
    TEST_ASSERT_EQUAL_UINT32(0u,
                             dispatch(ND_POWER_EVENT_AC_LOST, 0u, 1));
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_LOW_POWER, nd_power_fsm_state(fsm));
    TEST_ASSERT_EQUAL_UINT32(0u,
                             dispatch(ND_POWER_EVENT_AC_RESTORED, 0u, 1));
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_FULL, nd_power_fsm_state(fsm));
    TEST_ASSERT_TRUE((nd_power_fsm_wakeup_reasons(fsm) & ND_WAKE_AC_RESTORE) != 0u);
}

static void test_sleep_rejected_while_active_or_ring_nonempty(void)
{
    fsm = nd_power_fsm_init(&fsm_storage);
    TEST_ASSERT_NOT_NULL(fsm);
    TEST_ASSERT_EQUAL_INT(0, nd_power_fsm_hold(fsm, ND_ACTIVE_STORAGE));
    TEST_ASSERT_EQUAL_UINT32(ND_POWER_EFFECT_REJECT_SLEEP,
                             dispatch(ND_POWER_EVENT_SLEEP_REQUEST, 0u, 1));
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_FULL, nd_power_fsm_state(fsm));
    TEST_ASSERT_EQUAL_INT(0, nd_power_fsm_release(fsm, ND_ACTIVE_STORAGE));
    TEST_ASSERT_EQUAL_UINT32(ND_POWER_EFFECT_REJECT_SLEEP,
                             dispatch(ND_POWER_EVENT_SLEEP_REQUEST, 0u, 0));
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_FULL, nd_power_fsm_state(fsm));
    TEST_ASSERT_EQUAL_UINT32(ND_POWER_EFFECT_ENTER_DEEP_SLEEP,
                             dispatch(ND_POWER_EVENT_SLEEP_REQUEST, 0u, 1));
    TEST_ASSERT_EQUAL_INT(ND_POWER_DEEP_SLEEP, nd_power_fsm_state(fsm));
}

static void test_job_started_wakes_sleep_and_keeps_invariant(void)
{
    fsm = nd_power_fsm_init(&fsm_storage);
    TEST_ASSERT_NOT_NULL(fsm);
    TEST_ASSERT_EQUAL_UINT32(ND_POWER_EFFECT_ENTER_DEEP_SLEEP,
                             dispatch(ND_POWER_EVENT_SLEEP_REQUEST, 0u, 1));
    TEST_ASSERT_EQUAL_INT(ND_POWER_DEEP_SLEEP, nd_power_fsm_state(fsm));
    TEST_ASSERT_TRUE((dispatch(ND_POWER_EVENT_JOB_STARTED, ND_ACTIVE_ESAM, 1)
                      & ND_POWER_EFFECT_WAKE_FAST) != 0u);
    TEST_ASSERT_NOT_EQUAL(ND_POWER_DEEP_SLEEP, nd_power_fsm_state(fsm));
    TEST_ASSERT_TRUE(nd_power_fsm_mask(fsm) != 0u);
    TEST_ASSERT_EQUAL_UINT32(ND_POWER_EFFECT_REJECT_SLEEP,
                             dispatch(ND_POWER_EVENT_SLEEP_REQUEST, 0u, 1));
    (void)dispatch(ND_POWER_EVENT_JOB_FINISHED, ND_ACTIVE_ESAM, 1);
    TEST_ASSERT_EQUAL_UINT32(0u, nd_power_fsm_mask(fsm));
    TEST_ASSERT_EQUAL_UINT32(ND_POWER_EFFECT_ENTER_DEEP_SLEEP,
                             dispatch(ND_POWER_EVENT_SLEEP_REQUEST, 0u, 1));
}

static void test_brownout_preempts_and_commits_once(void)
{
    nd_power_effects_t effects;

    fsm = nd_power_fsm_init(&fsm_storage);
    TEST_ASSERT_NOT_NULL(fsm);
    (void)dispatch(ND_POWER_EVENT_AC_LOST, 0u, 1);
    effects = dispatch(ND_POWER_EVENT_BROWNOUT, 0u, 1);
    TEST_ASSERT_EQUAL_INT(ND_POWER_BROWNOUT_SAVING, nd_power_fsm_state(fsm));
    TEST_ASSERT_TRUE((effects & ND_POWER_EFFECT_GATE_NONESSENTIAL) != 0u);
    TEST_ASSERT_TRUE((effects & ND_POWER_EFFECT_COMMIT_DELTA) != 0u);
    TEST_ASSERT_TRUE((nd_power_fsm_wakeup_reasons(fsm) & ND_WAKE_BROWNOUT) != 0u);
    TEST_ASSERT_EQUAL_UINT32(0u, dispatch(ND_POWER_EVENT_BROWNOUT, 0u, 1)
                                     & ND_POWER_EFFECT_COMMIT_DELTA);
    TEST_ASSERT_EQUAL_UINT32(0u,
                             dispatch(ND_POWER_EVENT_LVD_CLEARED, 0u, 1));
    TEST_ASSERT_EQUAL_INT(ND_POWER_BROWNOUT_SAVING, nd_power_fsm_state(fsm));
    TEST_ASSERT_EQUAL_UINT32(0u,
                             dispatch(ND_POWER_EVENT_DELTA_COMMITTED, 0u, 1));
    /* The latched LVD clear drains on the commit, without a second edge. */
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_LOW_POWER, nd_power_fsm_state(fsm));
}

static void test_ac_restore_during_brownout_waits_for_commit(void)
{
    fsm = nd_power_fsm_init(&fsm_storage);
    TEST_ASSERT_NOT_NULL(fsm);
    (void)dispatch(ND_POWER_EVENT_BROWNOUT, 0u, 1);
    TEST_ASSERT_EQUAL_UINT32(0u,
                             dispatch(ND_POWER_EVENT_AC_RESTORED, 0u, 1));
    TEST_ASSERT_EQUAL_INT(ND_POWER_BROWNOUT_SAVING, nd_power_fsm_state(fsm));
    TEST_ASSERT_EQUAL_INT(0, nd_power_fsm_sleep_allowed(fsm, 1));
    TEST_ASSERT_EQUAL_UINT32(0u,
                             dispatch(ND_POWER_EVENT_DELTA_COMMITTED, 0u, 1));
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_FULL, nd_power_fsm_state(fsm));
}

static void test_lvd_cleared_before_commit_exits_on_commit(void)
{
    fsm = nd_power_fsm_init(&fsm_storage);
    TEST_ASSERT_NOT_NULL(fsm);
    (void)dispatch(ND_POWER_EVENT_AC_LOST, 0u, 1);
    (void)dispatch(ND_POWER_EVENT_BROWNOUT, 0u, 1);
    TEST_ASSERT_EQUAL_UINT32(0u,
                             dispatch(ND_POWER_EVENT_LVD_CLEARED, 0u, 1));
    TEST_ASSERT_EQUAL_INT(ND_POWER_BROWNOUT_SAVING, nd_power_fsm_state(fsm));
    TEST_ASSERT_EQUAL_UINT32(0u,
                             dispatch(ND_POWER_EVENT_DELTA_COMMITTED, 0u, 1));
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_LOW_POWER, nd_power_fsm_state(fsm));
    TEST_ASSERT_EQUAL_INT(1, nd_power_fsm_sleep_allowed(fsm, 1));
}

static void test_brownout_stays_saving_until_lvd_clears(void)
{
    fsm = nd_power_fsm_init(&fsm_storage);
    TEST_ASSERT_NOT_NULL(fsm);
    (void)dispatch(ND_POWER_EVENT_BROWNOUT, 0u, 1);
    (void)dispatch(ND_POWER_EVENT_DELTA_COMMITTED, 0u, 1);
    /* LVD is still active: the brownout save holds the FSM in place. */
    TEST_ASSERT_EQUAL_INT(ND_POWER_BROWNOUT_SAVING, nd_power_fsm_state(fsm));
    TEST_ASSERT_EQUAL_UINT32(0u,
                             dispatch(ND_POWER_EVENT_LVD_CLEARED, 0u, 1));
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_LOW_POWER, nd_power_fsm_state(fsm));
}

static void test_ac_restore_from_deep_sleep_wakes_fast(void)
{
    nd_power_effects_t effects;

    fsm = nd_power_fsm_init(&fsm_storage);
    TEST_ASSERT_NOT_NULL(fsm);
    (void)dispatch(ND_POWER_EVENT_SLEEP_REQUEST, 0u, 1);
    TEST_ASSERT_EQUAL_INT(ND_POWER_DEEP_SLEEP, nd_power_fsm_state(fsm));
    effects = dispatch(ND_POWER_EVENT_AC_RESTORED, 0u, 1);
    TEST_ASSERT_TRUE((effects & ND_POWER_EFFECT_WAKE_FAST) != 0u);
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_FULL, nd_power_fsm_state(fsm));
}

static void test_brownout_while_sleeping_wakes(void)
{
    nd_power_effects_t effects;

    fsm = nd_power_fsm_init(&fsm_storage);
    TEST_ASSERT_NOT_NULL(fsm);
    (void)dispatch(ND_POWER_EVENT_SLEEP_REQUEST, 0u, 1);
    TEST_ASSERT_EQUAL_INT(ND_POWER_DEEP_SLEEP, nd_power_fsm_state(fsm));
    effects = dispatch(ND_POWER_EVENT_BROWNOUT, 0u, 1);
    TEST_ASSERT_EQUAL_INT(ND_POWER_BROWNOUT_SAVING, nd_power_fsm_state(fsm));
    TEST_ASSERT_TRUE((effects & ND_POWER_EFFECT_WAKE_FAST) != 0u);
    TEST_ASSERT_TRUE((effects & ND_POWER_EFFECT_COMMIT_DELTA) != 0u);
}

/* An AC restore that happened before the brownout must not exit the save
 * after DELTA_COMMITTED; the LVD clear then drains to RUN_LOW_POWER. */
static void test_ac_before_brownout_does_not_exit_saving(void)
{
    fsm = nd_power_fsm_init(&fsm_storage);
    TEST_ASSERT_NOT_NULL(fsm);
    (void)dispatch(ND_POWER_EVENT_AC_LOST, 0u, 1);
    (void)dispatch(ND_POWER_EVENT_AC_RESTORED, 0u, 1);
    (void)dispatch(ND_POWER_EVENT_BROWNOUT, 0u, 1);
    TEST_ASSERT_EQUAL_UINT32(0u,
                             dispatch(ND_POWER_EVENT_DELTA_COMMITTED, 0u, 1));
    TEST_ASSERT_EQUAL_INT(ND_POWER_BROWNOUT_SAVING, nd_power_fsm_state(fsm));
    TEST_ASSERT_EQUAL_UINT32(ND_POWER_EFFECT_REJECT_SLEEP,
                             dispatch(ND_POWER_EVENT_SLEEP_REQUEST, 0u, 1));
    (void)dispatch(ND_POWER_EVENT_LVD_CLEARED, 0u, 1);
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_LOW_POWER, nd_power_fsm_state(fsm));
}

/* A second brownout re-arms the LVD latch and forgets the restore. */
static void test_second_brownout_clears_the_ac_latch(void)
{
    fsm = nd_power_fsm_init(&fsm_storage);
    TEST_ASSERT_NOT_NULL(fsm);
    (void)dispatch(ND_POWER_EVENT_BROWNOUT, 0u, 1);
    (void)dispatch(ND_POWER_EVENT_AC_RESTORED, 0u, 1);
    (void)dispatch(ND_POWER_EVENT_BROWNOUT, 0u, 1);
    TEST_ASSERT_EQUAL_UINT32(0u,
                             dispatch(ND_POWER_EVENT_DELTA_COMMITTED, 0u, 1));
    TEST_ASSERT_EQUAL_INT(ND_POWER_BROWNOUT_SAVING, nd_power_fsm_state(fsm));
}

/* A WAKEUP carrying the AC-restore reason after the brownout lets the
 * commit exit to RUN_FULL even though LVD has not been cleared yet. */
static void test_wakeup_ac_restore_after_brownout_exits_full(void)
{
    fsm = nd_power_fsm_init(&fsm_storage);
    TEST_ASSERT_NOT_NULL(fsm);
    (void)dispatch(ND_POWER_EVENT_BROWNOUT, 0u, 1);
    (void)dispatch(ND_POWER_EVENT_WAKEUP, ND_WAKE_AC_RESTORE, 1);
    (void)dispatch(ND_POWER_EVENT_DELTA_COMMITTED, 0u, 1);
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_FULL, nd_power_fsm_state(fsm));
}

static void test_clock_fault_is_latched_and_reported(void)
{
    fsm = nd_power_fsm_init(&fsm_storage);
    TEST_ASSERT_NOT_NULL(fsm);
    TEST_ASSERT_EQUAL_UINT32(ND_POWER_EFFECT_EMIT_CLOCK_FAULT,
                             dispatch(ND_POWER_EVENT_CLOCK_FAULT, 0u, 1));
    TEST_ASSERT_TRUE((nd_power_fsm_wakeup_reasons(fsm) & ND_WAKE_CLOCK_FAULT) != 0u);
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_FULL, nd_power_fsm_state(fsm));
}

static void test_timebase_is_monotonic_across_sleep_and_wrap(void)
{
    nd_timebase_t *timebase;

    timebase = nd_timebase_init(&timebase_storage, ND_TIMEBASE_SOURCE_LSE,
                                24u);
    TEST_ASSERT_NOT_NULL(timebase);
    TEST_ASSERT_EQUAL_INT(0, nd_timebase_update(
                                 timebase, 0xFFFFFFu - 9u,
                                 ND_TIMEBASE_SOURCE_LSE));
    TEST_ASSERT_EQUAL_INT(0, nd_timebase_update(
                                 timebase, 0xFFFFFFu,
                                 ND_TIMEBASE_SOURCE_LSE));
    TEST_ASSERT_EQUAL_UINT64(9u, nd_timebase_ticks(timebase));
    TEST_ASSERT_EQUAL_INT(0, nd_timebase_update(timebase, 20u,
                                                ND_TIMEBASE_SOURCE_LSE));
    TEST_ASSERT_EQUAL_UINT64(30u, nd_timebase_ticks(timebase));
    TEST_ASSERT_EQUAL_UINT64(30u,
                             nd_timebase_wall_clock_adjust(timebase));
}

static void test_timebase_source_fault_credits_no_time(void)
{
    nd_timebase_t *timebase;

    timebase = nd_timebase_init(&timebase_storage, ND_TIMEBASE_SOURCE_LSE,
                                24u);
    TEST_ASSERT_NOT_NULL(timebase);
    TEST_ASSERT_EQUAL_INT(0, nd_timebase_update(timebase, 1000u,
                                                ND_TIMEBASE_SOURCE_LSE));
    TEST_ASSERT_EQUAL_INT(1, nd_timebase_update(timebase, 5000u,
                                                ND_TIMEBASE_SOURCE_RC));
    TEST_ASSERT_EQUAL_UINT64(0u, nd_timebase_ticks(timebase));
    TEST_ASSERT_EQUAL_UINT8(1u, nd_timebase_fault(timebase));
    TEST_ASSERT_EQUAL_INT(0, nd_timebase_update(timebase, 5001u,
                                                ND_TIMEBASE_SOURCE_RC));
    TEST_ASSERT_EQUAL_UINT64(1u, nd_timebase_ticks(timebase));
}

static void test_timebase_deadlines(void)
{
    nd_timebase_t *timebase;
    uint64_t deadline = 0u;

    timebase = nd_timebase_init(&timebase_storage, ND_TIMEBASE_SOURCE_LSE,
                                24u);
    TEST_ASSERT_NOT_NULL(timebase);
    (void)nd_timebase_update(timebase, 0u, ND_TIMEBASE_SOURCE_LSE);
    (void)nd_timebase_update(timebase, 10u, ND_TIMEBASE_SOURCE_LSE);
    TEST_ASSERT_EQUAL_UINT64(10u, nd_timebase_ticks(timebase));
    TEST_ASSERT_EQUAL_UINT64(32768u, nd_timebase_ms_to_ticks(1000u));
    TEST_ASSERT_EQUAL_UINT64(0u, nd_timebase_ms_to_ticks(0u));
    TEST_ASSERT_EQUAL_INT(0, nd_timebase_deadline(timebase, 1000u,
                                                  &deadline));
    TEST_ASSERT_EQUAL_UINT64(10u + 32768u, deadline);
    TEST_ASSERT_EQUAL_INT(0, nd_timebase_expired(deadline - 1u, deadline));
    TEST_ASSERT_EQUAL_INT(1, nd_timebase_expired(deadline, deadline));
    TEST_ASSERT_EQUAL_INT(1, nd_timebase_expired(deadline + 1u, deadline));
}

/* A 16-bit SoC counter (STM32U5 LPTIM, MCXN947 LPTMR) must wrap at
 * 0xFFFF, not at the 24-bit mask the V85XXP uses. */
static void test_timebase_16bit_counter_wraps_at_16_bits(void)
{
    nd_timebase_t *timebase;
    uint64_t deadline = 0u;

    timebase = nd_timebase_init(&timebase_storage, ND_TIMEBASE_SOURCE_LSE,
                                16u);
    TEST_ASSERT_NOT_NULL(timebase);
    (void)nd_timebase_update(timebase, 0xFFFEu, ND_TIMEBASE_SOURCE_LSE);
    TEST_ASSERT_EQUAL_INT(0, nd_timebase_deadline(timebase, 60000u, &deadline));
    (void)nd_timebase_update(timebase, 0xFFFFu, ND_TIMEBASE_SOURCE_LSE);
    uint64_t before = nd_timebase_ticks(timebase);
    TEST_ASSERT_EQUAL_INT(0, nd_timebase_expired(before, deadline));
    (void)nd_timebase_update(timebase, 0x0000u, ND_TIMEBASE_SOURCE_LSE);
    TEST_ASSERT_EQUAL_UINT64(1u, nd_timebase_ticks(timebase) - before);
    TEST_ASSERT_EQUAL_INT(0, nd_timebase_expired(nd_timebase_ticks(timebase),
                                                 deadline));
}

static void test_timebase_rejects_invalid_width(void)
{
    TEST_ASSERT_NULL(nd_timebase_init(&timebase_storage,
                                      ND_TIMEBASE_SOURCE_LSE, 0u));
    TEST_ASSERT_NULL(nd_timebase_init(&timebase_storage,
                                      ND_TIMEBASE_SOURCE_LSE, 33u));
}

/* A 32-bit counter uses the full mask and still credits one tick across the
 * 32-bit rollover. */
static void test_timebase_32bit_counter_uses_the_full_mask(void)
{
    nd_timebase_t *timebase =
        nd_timebase_init(&timebase_storage, ND_TIMEBASE_SOURCE_LSE, 32u);

    TEST_ASSERT_NOT_NULL(timebase);
    (void)nd_timebase_update(timebase, 0xFFFFFFFEu, ND_TIMEBASE_SOURCE_LSE);
    (void)nd_timebase_update(timebase, 0xFFFFFFFFu, ND_TIMEBASE_SOURCE_LSE);
    uint64_t before = nd_timebase_ticks(timebase);
    (void)nd_timebase_update(timebase, 0x00000000u, ND_TIMEBASE_SOURCE_LSE);
    TEST_ASSERT_EQUAL_UINT64(1u, nd_timebase_ticks(timebase) - before);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_initial_state_is_run_full);
    RUN_TEST(test_ac_events_select_profiles);
    RUN_TEST(test_sleep_rejected_while_active_or_ring_nonempty);
    RUN_TEST(test_job_started_wakes_sleep_and_keeps_invariant);
    RUN_TEST(test_brownout_preempts_and_commits_once);
    RUN_TEST(test_ac_restore_during_brownout_waits_for_commit);
    RUN_TEST(test_lvd_cleared_before_commit_exits_on_commit);
    RUN_TEST(test_brownout_stays_saving_until_lvd_clears);
    RUN_TEST(test_ac_restore_from_deep_sleep_wakes_fast);
    RUN_TEST(test_brownout_while_sleeping_wakes);
    RUN_TEST(test_ac_before_brownout_does_not_exit_saving);
    RUN_TEST(test_second_brownout_clears_the_ac_latch);
    RUN_TEST(test_wakeup_ac_restore_after_brownout_exits_full);
    RUN_TEST(test_clock_fault_is_latched_and_reported);
    RUN_TEST(test_timebase_is_monotonic_across_sleep_and_wrap);
    RUN_TEST(test_timebase_source_fault_credits_no_time);
    RUN_TEST(test_timebase_deadlines);
    RUN_TEST(test_timebase_16bit_counter_wraps_at_16_bits);
    RUN_TEST(test_timebase_32bit_counter_uses_the_full_mask);
    RUN_TEST(test_timebase_rejects_invalid_width);
    return UNITY_END();
}
