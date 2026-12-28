#include "components/core/rt_sched/nd_rt_sched.h"

#include <stddef.h>
#include <stdint.h>

#define ND_RT_AGE_SCALE 8u

struct nd_rt_sched_task {
    uint32_t next_due_us;
    uint32_t last_due_us;
    uint32_t measured_max_us;
    uint32_t peak_us;
    uint32_t total_us;
    uint32_t invocations;
    uint32_t overrun;
    uint32_t slip;
    uint32_t age;
    uint8_t dispatched;
    uint8_t slip_at_start;
};

struct nd_rt_sched {
    const nd_rt_task_desc_t *descs;
    uint32_t task_count;
    uint32_t guard_us;
    uint32_t flags;
    uint32_t util_declared_permille;
    uint32_t util_measured_permille;
    struct nd_rt_sched_task tasks[ND_RT_SCHED_MAX_TASKS];
};

_Static_assert(sizeof(struct nd_rt_sched) <= ND_RT_SCHED_STORAGE_BYTES,
               "nd_rt_sched does not fit its caller-allocated storage");
_Static_assert(_Alignof(struct nd_rt_sched) <= _Alignof(nd_rt_sched_storage_t),
               "nd_rt_sched storage is under-aligned");

static uint32_t sat_add_u32(uint32_t value, uint32_t delta)
{
    if (delta > UINT32_MAX - value) {
        return UINT32_MAX;
    }
    return value + delta;
}

/*
 * Microsecond timers wrap every 71.58 minutes. Keep the modular arithmetic in
 * 64-bit limbs and mask to the low word so the wrap is intentional and does
 * not trip signed/unsigned overflow instrumentation.
 */
static uint32_t wrap_add_u32(uint32_t lhs, uint32_t rhs)
{
    uint64_t sum = (uint64_t)lhs + (uint64_t)rhs;
    return (uint32_t)(sum & 0xFFFFFFFFULL);
}

static uint32_t wrap_sub_u32(uint32_t lhs, uint32_t rhs)
{
    uint64_t diff = (uint64_t)lhs + 0x100000000ULL - (uint64_t)rhs;
    return (uint32_t)(diff & 0xFFFFFFFFULL);
}

static int due_not_reached(uint32_t now_us, uint32_t due_us)
{
    /* Equivalent to (int32_t)(now_us - due_us) < 0 on two's-complement. */
    return (wrap_sub_u32(now_us, due_us) & 0x80000000u) != 0u;
}

static int completed_late(uint32_t now_us, uint32_t due_us,
                          uint32_t deadline_us)
{
    /* Equivalent to (int32_t)(now - due) > 0 && (uint32_t)(now - due) > deadline. */
    uint32_t delta = wrap_sub_u32(now_us, due_us);
    return delta != 0u && (delta & 0x80000000u) == 0u
           && delta > deadline_us;
}

static uint32_t task_util_permille(uint32_t runtime_us, uint32_t period_us)
{
    uint64_t value;
    if (period_us == 0u) {
        return 0u;
    }
    value = ((uint64_t)runtime_us * 1000u) / (uint64_t)period_us;
    if (value > (uint64_t)UINT32_MAX) {
        return UINT32_MAX;
    }
    return (uint32_t)value;
}

static uint32_t compute_utilization(const struct nd_rt_sched *sched,
                                    int measured)
{
    uint64_t total = 0u;
    if (sched == NULL || sched->descs == NULL) {
        return 0u;
    }
    for (uint32_t index = 0u; index < sched->task_count; index++) {
        uint32_t runtime = measured
            ? sched->tasks[index].measured_max_us
            : sched->descs[index].declared_max_us;
        total += (uint64_t)task_util_permille(runtime,
                                              sched->descs[index].period_us);
        if (total > (uint64_t)UINT32_MAX) {
            return UINT32_MAX;
        }
    }
    return (uint32_t)total;
}

static void refresh_util_flags(struct nd_rt_sched *sched)
{
    sched->util_declared_permille =
        compute_utilization(sched, 0);
    sched->util_measured_permille =
        compute_utilization(sched, 1);
    if (sched->util_declared_permille > 700u
        || sched->util_measured_permille > 700u) {
        sched->flags |= (uint32_t)ND_RT_UTIL_WARN;
    } else {
        sched->flags &= ~(uint32_t)ND_RT_UTIL_WARN;
    }
}

nd_rt_sched_t *nd_rt_sched_init(nd_rt_sched_storage_t *storage,
                                const nd_rt_task_desc_t *descs,
                                size_t task_count, uint32_t guard_us)
{
    struct nd_rt_sched *sched;
    if (storage == NULL || task_count > (size_t)ND_RT_SCHED_MAX_TASKS
        || (descs == NULL && task_count != 0u)) {
        return NULL;
    }
    sched = (struct nd_rt_sched *)(void *)storage;
    sched->descs = descs;
    sched->task_count = (uint32_t)task_count;
    sched->guard_us = guard_us;
    sched->flags = 0u;
    sched->util_declared_permille = 0u;
    sched->util_measured_permille = 0u;
    for (uint32_t index = 0u; index < ND_RT_SCHED_MAX_TASKS; index++) {
        sched->tasks[index].next_due_us = 0u;
        sched->tasks[index].last_due_us = 0u;
        sched->tasks[index].measured_max_us = 0u;
        sched->tasks[index].peak_us = 0u;
        sched->tasks[index].total_us = 0u;
        sched->tasks[index].invocations = 0u;
        sched->tasks[index].overrun = 0u;
        sched->tasks[index].slip = 0u;
        sched->tasks[index].age = 0u;
        sched->tasks[index].dispatched = 0u;
        sched->tasks[index].slip_at_start = 0u;
    }
    refresh_util_flags(sched);
    return sched;
}

static uint32_t effective_priority(uint8_t base_priority, uint32_t age)
{
    uint32_t score = (uint32_t)base_priority * ND_RT_AGE_SCALE;
    uint32_t discount = age > score ? score : age;
    return score - discount;
}

int nd_rt_sched_next(nd_rt_sched_t *sched, uint32_t now_us,
                     uint32_t remaining_budget_us)
{
    int chosen = ND_RT_SCHED_NONE;
    uint32_t best_score = 0u;
    uint32_t best_age = 0u;

    if (sched == NULL || sched->descs == NULL || sched->task_count == 0u) {
        return ND_RT_SCHED_NONE;
    }
    for (uint32_t index = 0u; index < sched->task_count; index++) {
        const nd_rt_task_desc_t *desc = &sched->descs[index];
        struct nd_rt_sched_task *task = &sched->tasks[index];
        uint32_t declared = desc->declared_max_us;
        uint32_t guard = sched->guard_us;
        uint32_t score;
        uint32_t age;
        if (desc->period_us == 0u || task->dispatched != 0u
            || due_not_reached(now_us, task->next_due_us)) {
            continue;
        }
        if (desc->overbudget_policy == ND_RT_OVERBUDGET_POLICY_DEFER
            && task->measured_max_us > declared) {
            declared = task->measured_max_us;
        }
        if (declared > remaining_budget_us
            || guard > remaining_budget_us - declared) {
            continue;
        }
        age = task->age;
        score = effective_priority(desc->base_priority, age);
        if (chosen == ND_RT_SCHED_NONE || score < best_score
            || (score == best_score && age > best_age)
            || (score == best_score && age == best_age
                && index < (uint32_t)chosen)) {
            chosen = (int)index;
            best_score = score;
            best_age = age;
        }
    }
    for (uint32_t index = 0u; index < sched->task_count; index++) {
        const nd_rt_task_desc_t *desc = &sched->descs[index];
        struct nd_rt_sched_task *task = &sched->tasks[index];
        if (desc->period_us == 0u || task->dispatched != 0u
            || due_not_reached(now_us, task->next_due_us)
            || (int)index == chosen) {
            continue;
        }
        if (task->age != UINT32_MAX) {
            task->age++;
        }
    }
    if (chosen != ND_RT_SCHED_NONE) {
        const nd_rt_task_desc_t *desc = &sched->descs[chosen];
        struct nd_rt_sched_task *task = &sched->tasks[chosen];
        task->last_due_us = task->next_due_us;
        task->dispatched = 1u;
        task->slip_at_start = 0u;
        if (completed_late(now_us, task->next_due_us, desc->deadline_us)) {
            task->slip = sat_add_u32(task->slip, 1u);
            task->slip_at_start = 1u;
        }
    }
    return chosen;
}

void nd_rt_sched_finish(nd_rt_sched_t *sched, int task_id, uint32_t now_us,
                        uint32_t elapsed_us)
{
    const nd_rt_task_desc_t *desc;
    struct nd_rt_sched_task *task;
    uint32_t due;

    if (sched == NULL || sched->descs == NULL || task_id < 0
        || (uint32_t)task_id >= sched->task_count) {
        return;
    }
    desc = &sched->descs[(uint32_t)task_id];
    task = &sched->tasks[(uint32_t)task_id];
    due = task->dispatched != 0u ? task->last_due_us : task->next_due_us;
    task->invocations = sat_add_u32(task->invocations, 1u);
    task->total_us = sat_add_u32(task->total_us, elapsed_us);
    if (elapsed_us > task->peak_us) {
        task->peak_us = elapsed_us;
    }
    if (elapsed_us >= task->measured_max_us) {
        task->measured_max_us = elapsed_us;
    } else {
        uint32_t decay = task->measured_max_us / 16u;
        uint32_t decayed;
        if (decay == 0u) {
            decay = 1u;
        }
        decayed = task->measured_max_us - decay;
        if (elapsed_us > decayed) {
            decayed = elapsed_us;
        }
        task->measured_max_us = decayed;
    }
    if (elapsed_us > desc->declared_max_us
        || task->measured_max_us > desc->declared_max_us) {
        sched->flags |= (uint32_t)ND_RT_OVERBUDGET_WARN;
    }
    if (elapsed_us > desc->declared_max_us) {
        task->overrun = sat_add_u32(task->overrun, 1u);
    }
    if (completed_late(now_us, due, desc->deadline_us)
        && task->slip_at_start == 0u) {
        task->slip = sat_add_u32(task->slip, 1u);
    }
    task->next_due_us = wrap_add_u32(due, desc->period_us);
    task->age = 0u;
    task->dispatched = 0u;
    task->slip_at_start = 0u;
    refresh_util_flags(sched);
}

uint32_t nd_rt_sched_task_count(const nd_rt_sched_t *sched)
{
    if (sched == NULL) {
        return 0u;
    }
    return sched->task_count;
}

const nd_rt_task_desc_t *nd_rt_sched_task_desc(const nd_rt_sched_t *sched,
                                               uint32_t task_id)
{
    if (sched == NULL || sched->descs == NULL
        || task_id >= sched->task_count) {
        return NULL;
    }
    return &sched->descs[task_id];
}

int nd_rt_sched_task_stats(const nd_rt_sched_t *sched, uint32_t task_id,
                           nd_rt_sched_task_stats_t *stats)
{
    const struct nd_rt_sched_task *task;
    if (sched == NULL || stats == NULL || task_id >= sched->task_count) {
        return -1;
    }
    task = &sched->tasks[task_id];
    stats->invocations = task->invocations;
    stats->max_us = task->measured_max_us;
    stats->peak_us = task->peak_us;
    stats->total_us = task->total_us;
    stats->overrun = task->overrun;
    stats->slip = task->slip;
    stats->age = task->age;
    return 0;
}

uint32_t nd_rt_sched_flags(const nd_rt_sched_t *sched)
{
    if (sched == NULL) {
        return 0u;
    }
    return sched->flags;
}

uint32_t nd_rt_sched_utilization_permille(const nd_rt_sched_t *sched)
{
    if (sched == NULL) {
        return 0u;
    }
    return sched->util_declared_permille;
}

uint32_t nd_rt_sched_measured_utilization_permille(const nd_rt_sched_t *sched)
{
    if (sched == NULL) {
        return 0u;
    }
    return sched->util_measured_permille;
}
