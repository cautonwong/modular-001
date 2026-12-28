/*
 * Bounded proof for the A-tier budget-admission scheduler and the event
 * completion generation/watchdog guards:
 * - returned task ids stay inside [0, task_count) or ND_RT_SCHED_NONE;
 * - declared_max_us + guard_us > remaining_budget_us is never admitted;
 * - a low-priority due task ages and is chosen before starvation;
 * - a mismatched completion generation is rejected and stale_count advances;
 * - a progress watchdog rejects whenever any required domain bit is missing.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/core/rt_sched/nd_rt_sched.c"
#include "components/core/rt_events/nd_rt_events.c"

static const nd_rt_task_desc_t admission_tasks[] = {
    {
        .name = "a",
        .period_us = 1000u,
        .deadline_us = 500u,
        .declared_max_us = 100u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
    {
        .name = "b",
        .period_us = 1000u,
        .deadline_us = 500u,
        .declared_max_us = 40u,
        .base_priority = 1u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
};

static const nd_rt_task_desc_t aging_tasks[] = {
    {
        .name = "high",
        .period_us = 1000u,
        .deadline_us = 500u,
        .declared_max_us = 10u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
    {
        .name = "low",
        .period_us = 1000u,
        .deadline_us = 500u,
        .declared_max_us = 10u,
        .base_priority = 1u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
};

static void check_index_and_admission_bounds(void)
{
    nd_rt_sched_storage_t storage;
    nd_rt_sched_t *sched = nd_rt_sched_init(&storage, admission_tasks, 2u, 5u);
    __CPROVER_assert(sched != NULL, "two-task scheduler initializes");
    __CPROVER_assert(nd_rt_sched_init(&storage, admission_tasks, 17u, 0u) == NULL,
                     "more than 16 tasks is rejected");
    uint32_t remaining;
    __CPROVER_assume(remaining <= 1000u);
    int selected = nd_rt_sched_next(sched, 0u, remaining);
    __CPROVER_assert(selected >= ND_RT_SCHED_NONE && selected < 2,
                     "selected task id is in range");
    if (selected == 0) {
        __CPROVER_assert(admission_tasks[0].declared_max_us <= remaining
                             && 5u <= remaining - admission_tasks[0].declared_max_us,
                         "task 0 admission requires declared_max + guard <= remaining");
    }
    if (selected == 1) {
        __CPROVER_assert(admission_tasks[1].declared_max_us <= remaining
                             && 5u <= remaining - admission_tasks[1].declared_max_us,
                         "task 1 admission requires declared_max + guard <= remaining");
    }
    if (remaining < 105u) {
        __CPROVER_assert(selected == ND_RT_SCHED_NONE || selected == 1,
                         "task 0 is never admitted below declared_max + guard");
    }
    if (remaining < 45u) {
        __CPROVER_assert(selected == ND_RT_SCHED_NONE,
                         "no task is admitted below its declared_max + guard");
    }
    __CPROVER_assert(nd_rt_sched_task_stats(sched, 2u, NULL) == -1,
                     "out-of-range stats request is rejected");
    __CPROVER_assert(nd_rt_sched_task_stats(sched, 0u, NULL) == -1,
                     "null stats output is rejected");
    __CPROVER_assert(nd_rt_sched_next(NULL, 0u, 100u) == ND_RT_SCHED_NONE,
                     "null scheduler does not admit");
}

static void check_aging_prevents_starvation(void)
{
    nd_rt_sched_storage_t storage;
    nd_rt_sched_t *sched = nd_rt_sched_init(&storage, aging_tasks, 2u, 5u);
    __CPROVER_assert(sched != NULL, "aging scheduler initializes");
    uint32_t now = 0u;
    int saw_low = 0;
    for (uint32_t call = 0u; call < 10u; call++) {
        int chosen = nd_rt_sched_next(sched, now, 100u);
        __CPROVER_assert(chosen == 0 || chosen == 1,
                         "every due call returns an in-range id");
        if (chosen == 1) {
            saw_low = 1;
        }
        nd_rt_sched_finish(sched, chosen, now, 1u);
        now = wrap_add_u32(now, 1000u);
    }
    __CPROVER_assert(saw_low == 1,
                     "aged low-priority task is selected instead of starving");
}

static void check_generation_rejects_stale(void)
{
    uint32_t expected;
    uint32_t actual;
    uint32_t stale;
    __CPROVER_assume(stale < UINT32_MAX);
    uint32_t before = stale;
    int matched = nd_evt_completion_match(expected, actual, &stale);
    if (expected == actual) {
        __CPROVER_assert(matched == 1, "matching generation is accepted");
        __CPROVER_assert(stale == before,
                         "matching generation does not bump stale_count");
    } else {
        __CPROVER_assert(matched == 0, "mismatched generation is rejected");
        __CPROVER_assert(stale == before + 1u,
                         "stale completion increments stale_count");
    }
}

static void check_progress_watchdog_requires_every_bit(void)
{
    uint32_t required;
    uint32_t seen;
    nd_progress_wdog_t wdog;
    uint32_t stalled = 0u;
    nd_progress_wdog_init(&wdog, required);
    nd_progress_wdog_heartbeat(&wdog, seen);
    int ready = nd_progress_wdog_ready_and_reset(&wdog, &stalled);
    if (required == 0u) {
        __CPROVER_assert(ready == 0,
                         "unconfigured zero-mask watchdog rejects feed");
        __CPROVER_assert(stalled == 0u,
                         "zero-mask watchdog reports no stalled mask");
    } else if ((required & ~seen) != 0u) {
        __CPROVER_assert(ready == 0, "missing required domain rejects feed");
        __CPROVER_assert(stalled == (required & ~seen),
                         "stalled mask reports every missing domain bit");
    } else {
        __CPROVER_assert(ready == 1, "all required domains allow feed");
        __CPROVER_assert(stalled == 0u, "ready watchdog clears stalled mask");
    }
}

int main(void)
{
    check_index_and_admission_bounds();
    check_aging_prevents_starvation();
    check_generation_rejects_stale();
    check_progress_watchdog_requires_every_bit();
    return 0;
}
