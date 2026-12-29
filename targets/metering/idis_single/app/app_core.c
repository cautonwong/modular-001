#include "app_core.h"
#include <stddef.h>
#include "components/storage/queue/nd_store_queue.h"
#include "infra/soc/v85xxp/v8500/clock_timebase.h"
#define APP_CORE_SCHED_GUARD_US 0u
#define APP_CORE_STORAGE_BUDGET_US 200u
static const nd_rt_task_desc_t app_core_tasks[APP_CORE_TASK_COUNT] = { { "EVENTS_POLL", 10000u, 20000u, 100u, 0u, ND_RT_OVERBUDGET_POLICY_WARN }, { "STORAGE_STEP", 10000u, 20000u, 200u, 0u, ND_RT_OVERBUDGET_POLICY_DEFER }, { "METER_PERIODIC", 1000000u, 2000000u, 1000u, 0u, ND_RT_OVERBUDGET_POLICY_WARN }, };
static nd_timebase_source_t timebase_source(void) {
    return nd_v85xxp_lptim_is_lse() ? ND_TIMEBASE_SOURCE_LSE : ND_TIMEBASE_SOURCE_RC; }
static void refresh_timebase(const nd_app_core_t *core) {
    if (core != NULL && core->timebase != NULL) {
        (void)nd_timebase_update(core->timebase, nd_v85xxp_lptim_raw(), timebase_source());
    } }
static int handle_event(nd_app_core_t *core, const nd_rtc_event_t *event) {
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
    return 0; }
static int event_trampoline(const nd_rtc_event_t *event, void *ctx) {
    return handle_event(ctx, event); }
static int app_core_run_task(nd_app_core_t *core, int task, uint32_t now_us) {
    switch (task) {
    case APP_CORE_TASK_EVENTS_POLL:
        return app_poll_once(core);
    case APP_CORE_TASK_STORAGE_STEP:
        return core->store_queue != NULL
            ? nd_store_queue_step(core->store_queue, now_us, APP_CORE_STORAGE_BUDGET_US)
            : 0;
    case APP_CORE_TASK_METER_PERIODIC:
        idis_app_meter_periodic();
        return 0;
    default:
        return 0;
    } }
void app_core_init(nd_app_core_t *core) {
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
    for (uint32_t index = 0u; index < (uint32_t)APP_CORE_TASK_COUNT; index++) {
        core->task_due[index] = 0u;
    }
    core->last_effects = 0u;
    core->critical_save = NULL;
    core->periodic_save = NULL;
    core->brownout_capture = NULL; }
void app_core_bind_store_queue(nd_app_core_t *core, nd_store_queue_t *queue) {
    if (core != NULL) {
        core->store_queue = queue;
    } }
void app_core_tick_from_isr(nd_app_core_t *core) {
    if (core == NULL || core->events == NULL) {
        return;
    }
    if (nd_timebase_update(core->timebase, nd_v85xxp_lptim_raw(), timebase_source()) != 0) {
        (void)nd_rtc_post(core->events, EVT_CLOCK_FAULT, ND_WAKE_CLOCK_FAULT);
    }
    (void)nd_rtc_post(core->events, EVT_LPTIM_TICK, 0u); }
int app_core_post_from_isr(nd_app_core_t *core, nd_rtc_event_type_t type, uint32_t data) {
    return nd_rtc_post(core != NULL ? core->events : NULL, type, data); }
int app_poll_once(nd_app_core_t *core) {
    if (core == NULL) {
        return 0;
    }
    return nd_rtc_poll_once(core->events, event_trampoline, core); }
static int task_is_due(const nd_app_core_t *core, int task, uint32_t now_us) {
    return ((now_us - core->task_due[task]) & 0x80000000u) == 0u; }
int app_core_sched_run(nd_app_core_t *core, uint32_t now_us, uint32_t slice_us) {
    int ran = 0;
    uint32_t ran_mask = 0u;
    if (core == NULL || core->sched == NULL) {
        return -1;
    }
    while (ran < APP_CORE_TASK_COUNT) {
        int pending = 0;
        for (int index = 0; index < APP_CORE_TASK_COUNT; index++) {
            if ((ran_mask & APP_CORE_TASK_BIT(index)) == 0u
                && task_is_due(core, index, now_us)) {
                pending = 1;
            }
        }
        if (pending == 0) {
            break;
        }
        int task = nd_rt_sched_next(core->sched, now_us, slice_us);
        uint32_t start;
        uint32_t elapsed;
        if (task == ND_RT_SCHED_NONE) {
            break;
        }
        start = app_core_now_us(core);
        (void)app_core_run_task(core, task, now_us);
        elapsed = app_core_now_us(core) - start;
        nd_rt_sched_finish(core->sched, task, now_us + elapsed, elapsed);
        core->task_due[task] = (uint32_t)((uint64_t)core->task_due[task]
                                          + app_core_tasks[task].period_us);
        nd_progress_wdog_heartbeat(&core->wdog, APP_CORE_TASK_BIT(task));
        ran_mask |= APP_CORE_TASK_BIT(task);
        ran++;
        if (elapsed >= slice_us) {
            break;
        }
        slice_us -= elapsed;
    }
    return ran; }
#ifdef __GNUC__
__attribute__((weak))
#endif
void idis_app_meter_periodic(void) { }
uint32_t app_core_now_us(const nd_app_core_t *core) {
    uint64_t ticks;
    refresh_timebase(core);
    if (core == NULL || core->timebase == NULL) {
        return 0u;
    }
    ticks = nd_timebase_ticks(core->timebase);
    return (uint32_t)((ticks * 1000000u) >> 15); }
int app_core_wdog_ready_and_reset(nd_app_core_t *core, uint32_t *stalled_mask) {
    if (stalled_mask != NULL) {
        *stalled_mask = 0u;
    }
    return core == NULL ? 0 : nd_progress_wdog_ready_and_reset(&core->wdog, stalled_mask); }
#if defined(__GNUC__) || defined(__clang__)
__attribute__((used))
#endif
size_t app_core_diag_dump(nd_app_core_t *core, char *out, size_t cap) {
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
    return nd_rt_diag_dump(out, cap, &queue, count, core->sched); }
nd_power_fsm_t *app_core_power(nd_app_core_t *core) {
    return core != NULL ? core->power : NULL; }
int app_core_rings_empty(const nd_app_core_t *core) {
    return core != NULL ? nd_rtc_events_empty(core->events) : 1; }
uint32_t app_core_now_ms(const nd_app_core_t *core) {
    return core != NULL ? nd_timebase_ms(core->timebase) : 0u; }
int app_core_can_sleep(const nd_app_core_t *core) {
    return core != NULL && nd_power_fsm_sleep_allowed(core->power, nd_rtc_events_empty(core->events)); }
void app_core_set_brownout_capture(nd_app_core_t *core, int (*capture)(void)) {
    if (core != NULL) {
        core->brownout_capture = capture;
    } }
void app_core_set_save_hooks(nd_app_core_t *core, int (*critical_save)(void), void (*periodic_save)(void)) {
    if (core != NULL) {
        core->critical_save = critical_save;
        core->periodic_save = periodic_save;
    } }
