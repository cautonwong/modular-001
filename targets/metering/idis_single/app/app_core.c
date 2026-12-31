#include "app_core.h"

#include <stddef.h>

#include "components/storage/queue/nd_store_queue.h"
#include "infra/soc/v85xxp/v8500/clock_timebase.h"

#define APP_CORE_SCHED_GUARD_US 0u
#define APP_CORE_STORAGE_BUDGET_US 200u

static const nd_rt_task_desc_t app_core_tasks[APP_CORE_TASK_COUNT] = {
    {
        .name = "EVENTS_POLL",
        .period_us = 10000u,
        .deadline_us = 20000u,
        .declared_max_us = 100u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
    {
        .name = "STORAGE_STEP",
        .period_us = 10000u,
        .deadline_us = 20000u,
        .declared_max_us = 200u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_DEFER,
    },
    {
        .name = "METER_PERIODIC",
        .period_us = 1000000u,
        .deadline_us = 2000000u,
        .declared_max_us = 1000u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
};

static nd_timebase_source_t timebase_source(void)
{
    return nd_v85xxp_lptim_is_lse() ? ND_TIMEBASE_SOURCE_LSE : ND_TIMEBASE_SOURCE_RC;
}

static uint32_t app_irq_lock(void)
{
#if defined(__arm__) || defined(__ARM_ARCH)
    uint32_t primask;
    __asm volatile("mrs %0, primask; cpsid i" : "=r"(primask) :: "memory");
    return primask;
#else
    return 0u;
#endif
}

static void app_irq_unlock(uint32_t primask)
{
#if defined(__arm__) || defined(__ARM_ARCH)
    if ((primask & 1u) == 0u) {
        __asm volatile("cpsie i" ::: "memory");
    }
#else
    (void)primask;
#endif
}

static void refresh_timebase(const nd_app_core_t *core)
{
    if (core != NULL && core->timebase != NULL) {
        uint32_t key = app_irq_lock();
        (void)nd_timebase_update(core->timebase, nd_v85xxp_lptim_raw(), timebase_source());
        app_irq_unlock(key);
    }
}

static int handle_event(nd_app_core_t *core, const nd_rtc_event_t *event)
{
    nd_power_event_t power_event;

    nd_evt_latest_publish(&core->latest, (uint32_t)event->type);
    switch (event->type) {
    case EVT_BROWNOUT:
        power_event.kind = ND_POWER_EVENT_BROWNOUT;
        power_event.value = 0u;
        core->last_effects = nd_power_fsm_dispatch(core->power, &power_event, nd_rtc_events_empty(core->events));
        if ((core->last_effects & ND_POWER_EFFECT_COMMIT_DELTA) != 0u && core->brownout_capture != NULL && core->brownout_capture() == 0) {
            /* Capture failed before an async job existed; release the FSM
             * latch so AC restore and the deferred critical save can proceed. */
            power_event.kind = ND_POWER_EVENT_DELTA_COMMITTED;
            core->last_effects = nd_power_fsm_dispatch(core->power, &power_event, nd_rtc_events_empty(core->events));
        }
        break;
    case EVT_CLOCK_FAULT:
        power_event.kind = ND_POWER_EVENT_CLOCK_FAULT;
        power_event.value = event->data != 0u ? event->data : ND_WAKE_CLOCK_FAULT;
        core->last_effects = nd_power_fsm_dispatch(core->power, &power_event, nd_rtc_events_empty(core->events));
        break;
    default:
        break;
    }
    return 0;
}

static int event_trampoline(const nd_rtc_event_t *event, void *ctx)
{
    return handle_event(ctx, event);
}

static int app_core_run_task(nd_app_core_t *core, int task, uint32_t now_us)
{
    switch (task) {
    case APP_CORE_TASK_EVENTS_POLL:
        return app_poll_once(core);
    case APP_CORE_TASK_STORAGE_STEP:
        if (core->store_queue != NULL) {
            return nd_store_queue_step(core->store_queue, now_us, APP_CORE_STORAGE_BUDGET_US);
        }
        return 0;
    case APP_CORE_TASK_METER_PERIODIC:
        idis_app_meter_periodic();
        return 0;
    default:
        return 0;
    }
}

void app_core_init(nd_app_core_t *core)
{
    if (core == NULL) {
        return;
    }
    core->events = nd_rtc_events_init(&core->events_storage, ND_RTC_P0_CAPACITY, ND_RTC_P1_CAPACITY, ND_RTC_P2_CAPACITY);
    core->power = nd_power_fsm_init(&core->power_storage);
    core->timebase = nd_timebase_init(&core->timebase_storage, timebase_source(), ND_V85XXP_LPTIM_BITS);
    (void)nd_timebase_update(core->timebase, nd_v85xxp_lptim_raw(), timebase_source());
    core->sched = nd_rt_sched_init(&core->sched_storage, app_core_tasks, APP_CORE_TASK_COUNT, APP_CORE_SCHED_GUARD_US);
    nd_progress_wdog_init(&core->wdog, APP_CORE_TASK_REQUIRED_MASK);
    nd_evt_latest_init(&core->latest);
    core->store_queue = NULL;
    core->last_effects = 0u;
    core->critical_save = NULL;
    core->periodic_save = NULL;
    core->brownout_capture = NULL;
}

void app_core_bind_store_queue(nd_app_core_t *core, nd_store_queue_t *queue)
{
    if (core != NULL) {
        core->store_queue = queue;
    }
}

void app_core_tick_from_isr(nd_app_core_t *core)
{
    if (core == NULL || core->events == NULL) {
        return;
    }
    {
        uint32_t key = app_irq_lock();
        int tb_rc = nd_timebase_update(core->timebase, nd_v85xxp_lptim_raw(), timebase_source());
        app_irq_unlock(key);
        if (tb_rc != 0) {
            (void)nd_rtc_post(core->events, EVT_CLOCK_FAULT, ND_WAKE_CLOCK_FAULT);
        }
    }
    (void)nd_rtc_post(core->events, EVT_LPTIM_TICK, 0u);
}

int app_core_post_from_isr(nd_app_core_t *core, nd_rtc_event_type_t type, uint32_t data)
{
    return nd_rtc_post(core != NULL ? core->events : NULL, type, data);
}

int app_poll_once(nd_app_core_t *core)
{
    if (core == NULL) {
        return 0;
    }
    return nd_rtc_poll_once(core->events, event_trampoline, core);
}

int app_core_sched_run(nd_app_core_t *core, uint32_t now_us, uint32_t slice_us)
{
    int ran = 0;
    uint32_t ran_mask = 0u;
    int urgent_event = 0;
    uint32_t urgent_elapsed = 0u;

    if (core == NULL || core->sched == NULL) {
        return -1;
    }
    /* Emergency events (clock fault, brownout, ...) must never wait for the
     * 10 ms EVENTS_POLL period: drain one immediately and give the evidence
     * watchdog the EVENTS_POLL heartbeat. The periodic task still records
     * its own admitted invocation below. */
    if (core->events != NULL && !nd_rtc_events_empty(core->events)) {
        uint32_t urgent_start = app_core_now_us(core);
        (void)app_poll_once(core);
        urgent_elapsed = app_core_now_us(core) - urgent_start;
        if (urgent_elapsed >= slice_us) {
            slice_us = 0u;
        } else {
            slice_us -= urgent_elapsed;
        }
        nd_progress_wdog_heartbeat(&core->wdog, APP_CORE_TASK_BIT(APP_CORE_TASK_EVENTS_POLL));
        urgent_event = 1;
    }
    while (ran < APP_CORE_TASK_COUNT) {
        int task = nd_rt_sched_next(core->sched, now_us, slice_us);
        uint32_t start;
        uint32_t elapsed;

        if (task == ND_RT_SCHED_NONE) {
            break;
        }
        if ((ran_mask & APP_CORE_TASK_BIT(task)) != 0u) {
            /* A late overdue task can remain due after finishing; clear its
             * in-flight marker without invoking the handler twice. */
            nd_rt_sched_finish(core->sched, task, now_us, 0u);
            break;
        }
        start = app_core_now_us(core);
        if (task == APP_CORE_TASK_EVENTS_POLL && urgent_event != 0) {
            elapsed = urgent_elapsed;
        } else {
            (void)app_core_run_task(core, task, now_us);
            elapsed = app_core_now_us(core) - start;
        }
        nd_rt_sched_finish(core->sched, task, now_us + elapsed, elapsed);
        nd_progress_wdog_heartbeat(&core->wdog, APP_CORE_TASK_BIT(task));
        ran_mask |= APP_CORE_TASK_BIT(task);
        ran++;
        if (elapsed >= slice_us) {
            break;
        }
        slice_us -= elapsed;
    }
    return ran;
}

#if defined(__GNUC__) || defined(__clang__)
__attribute__((weak))
#endif
void idis_app_meter_periodic(void)
{
}

uint32_t app_core_now_us(const nd_app_core_t *core)
{
    uint64_t ticks;

    refresh_timebase(core);
    if (core == NULL || core->timebase == NULL) {
        return 0u;
    }
    ticks = nd_timebase_ticks(core->timebase);
    return (uint32_t)((ticks * 1000000u) >> 15);
}

int app_core_wdog_ready_and_reset(nd_app_core_t *core, uint32_t *stalled_mask)
{
    if (stalled_mask != NULL) {
        *stalled_mask = 0u;
    }
    return core == NULL ? 0 : nd_progress_wdog_ready_and_reset(&core->wdog, stalled_mask);
}

#if defined(__GNUC__) || defined(__clang__)
#if defined(__has_attribute) && __has_attribute(retain)
__attribute__((used, retain))
#else
__attribute__((used))
#endif
#endif
size_t app_core_diag_dump(nd_app_core_t *core, char *out, size_t cap)
{
    nd_rt_queue_diag_t queue;
    size_t count = 0u;

    if (core == NULL) {
        return 0u;
    }
    if (core->store_queue != NULL) {
        nd_store_queue_stats_t stats;

        nd_store_queue_stats(core->store_queue, &stats);
        queue.depth = stats.depth;
        queue.current = stats.current;
        queue.high_watermark = stats.high_watermark;
        queue.rx = stats.rx_total;
        queue.dropped = stats.dropped;
        queue.coalesced = stats.coalesced;
        count = 1u;
    }
    return nd_rt_diag_dump(out, cap, &queue, count, core->sched);
}

nd_power_fsm_t *app_core_power(nd_app_core_t *core)
{
    return core != NULL ? core->power : NULL;
}

int app_core_rings_empty(const nd_app_core_t *core)
{
    return core != NULL ? nd_rtc_events_empty(core->events) : 1;
}

uint32_t app_core_now_ms(const nd_app_core_t *core)
{
    return core != NULL ? nd_timebase_ms(core->timebase) : 0u;
}

int app_core_can_sleep(const nd_app_core_t *core)
{
    if (core == NULL) {
        return 0;
    }
    if (core->store_queue != NULL && !nd_store_queue_empty(core->store_queue)) {
        return 0;
    }
    return nd_power_fsm_sleep_allowed(core->power, nd_rtc_events_empty(core->events));
}

void app_core_set_brownout_capture(nd_app_core_t *core, int (*capture)(void))
{
    if (core != NULL) {
        core->brownout_capture = capture;
    }
}

void app_core_set_save_hooks(nd_app_core_t *core, int (*critical_save)(void), void (*periodic_save)(void))
{
    if (core != NULL) {
        core->critical_save = critical_save;
        core->periodic_save = periodic_save;
    }
}
