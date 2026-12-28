#ifndef ND_CORE_RT_SCHED_ND_RT_SCHED_H
#define ND_CORE_RT_SCHED_ND_RT_SCHED_H

#include <stddef.h>
#include <stdint.h>

/*
 * A-tier budget-admission main-loop scheduler (V18a / C52a).
 *
 * Task descriptors are pure static data: names, timing numbers, priority and
 * overbudget policy only. There are no function pointers in a descriptor,
 * so dispatch stays a composition-root static switch and unresolved indirect
 * calls do not grow. The caller owns the aligned storage; no heap and no
 * mutable global state live in the component.
 */
#define ND_RT_SCHED_MAX_TASKS 16u
#define ND_RT_SCHED_NONE (-1)
#define ND_RT_SCHED_STORAGE_BYTES 1024u

typedef enum {
    ND_RT_OVERBUDGET_POLICY_WARN = 0,
    ND_RT_OVERBUDGET_POLICY_DEFER = 1
} nd_rt_overbudget_policy_t;

typedef struct {
    const char *name;
    uint32_t period_us;
    uint32_t deadline_us;
    uint32_t declared_max_us;
    uint8_t base_priority; /* smaller is higher priority */
    nd_rt_overbudget_policy_t overbudget_policy;
} nd_rt_task_desc_t;

typedef enum {
    ND_RT_UTIL_WARN = 1u << 0,
    ND_RT_OVERBUDGET_WARN = 1u << 1
} nd_rt_sched_flag_t;

typedef struct {
    uint32_t invocations;
    uint32_t max_us;
    uint32_t peak_us;
    uint32_t total_us;
    uint32_t overrun;
    uint32_t slip;
    uint32_t age;
} nd_rt_sched_task_stats_t;

typedef union {
    uint64_t align;
    uint8_t bytes[ND_RT_SCHED_STORAGE_BYTES];
} nd_rt_sched_storage_t;

_Static_assert(sizeof(nd_rt_sched_storage_t) >= ND_RT_SCHED_STORAGE_BYTES,
               "nd_rt_sched_storage_t is too small");
_Static_assert(_Alignof(nd_rt_sched_storage_t) >= _Alignof(uint64_t),
               "nd_rt_sched_storage_t is under-aligned");
_Static_assert(sizeof(nd_rt_task_desc_t) > sizeof(void *),
               "task descriptor must carry fixed fields, not only a pointer");

typedef struct nd_rt_sched nd_rt_sched_t;

nd_rt_sched_t *nd_rt_sched_init(nd_rt_sched_storage_t *storage,
                                const nd_rt_task_desc_t *descs,
                                size_t task_count, uint32_t guard_us);

/* Returns the next admitted task id, or ND_RT_SCHED_NONE. */
int nd_rt_sched_next(nd_rt_sched_t *sched, uint32_t now_us,
                     uint32_t remaining_budget_us);

void nd_rt_sched_finish(nd_rt_sched_t *sched, int task_id, uint32_t now_us,
                        uint32_t elapsed_us);

uint32_t nd_rt_sched_task_count(const nd_rt_sched_t *sched);
const nd_rt_task_desc_t *nd_rt_sched_task_desc(const nd_rt_sched_t *sched,
                                               uint32_t task_id);
int nd_rt_sched_task_stats(const nd_rt_sched_t *sched, uint32_t task_id,
                           nd_rt_sched_task_stats_t *stats);
uint32_t nd_rt_sched_flags(const nd_rt_sched_t *sched);

/* Integer only: sum(declared_max_us * 1000 / period_us). */
uint32_t nd_rt_sched_utilization_permille(const nd_rt_sched_t *sched);
uint32_t nd_rt_sched_measured_utilization_permille(const nd_rt_sched_t *sched);

#endif
