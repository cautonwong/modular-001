#include "app_core.h"

#include <stddef.h>

#include "infra/soc/v85xxp/v8500/clock_timebase.h"

static nd_timebase_source_t timebase_source(void)
{
    return nd_v85xxp_lptim_is_lse() ? ND_TIMEBASE_SOURCE_LSE
                                    : ND_TIMEBASE_SOURCE_RC;
}

static int handle_event(nd_app_core_t *core, const nd_rtc_event_t *event)
{
    nd_power_event_t power_event;

    switch (event->type) {
    case EVT_BROWNOUT:
        power_event.kind = ND_POWER_EVENT_BROWNOUT;
        power_event.value = 0u;
        core->last_effects = nd_power_fsm_dispatch(
            core->power, &power_event, nd_rtc_events_empty(core->events));
        if ((core->last_effects & ND_POWER_EFFECT_COMMIT_DELTA) != 0u
            && core->brownout_capture != NULL
            && core->brownout_capture() == 0) {
            /* Capture failed before an async job existed; release the FSM
             * latch so AC restore and the deferred critical save can proceed. */
            power_event.kind = ND_POWER_EVENT_DELTA_COMMITTED;
            core->last_effects = nd_power_fsm_dispatch(
                core->power, &power_event, nd_rtc_events_empty(core->events));
        }
        break;
    case EVT_CLOCK_FAULT:
        power_event.kind = ND_POWER_EVENT_CLOCK_FAULT;
        power_event.value = event->data != 0u ? event->data
                                              : ND_WAKE_CLOCK_FAULT;
        core->last_effects = nd_power_fsm_dispatch(
            core->power, &power_event, nd_rtc_events_empty(core->events));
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

void app_core_init(nd_app_core_t *core)
{
    if (core == NULL) {
        return;
    }
    core->events = nd_rtc_events_init(&core->events_storage,
                                      ND_RTC_P0_CAPACITY, ND_RTC_P1_CAPACITY,
                                      ND_RTC_P2_CAPACITY);
    core->power = nd_power_fsm_init(&core->power_storage);
    core->timebase = nd_timebase_init(&core->timebase_storage,
                                      timebase_source(),
                                      ND_V85XXP_LPTIM_BITS);
    (void)nd_timebase_update(core->timebase, nd_v85xxp_lptim_raw(),
                             timebase_source());
    core->last_effects = 0u;
    core->critical_save = NULL;
    core->periodic_save = NULL;
    core->brownout_capture = NULL;
}

void app_core_tick_from_isr(nd_app_core_t *core)
{
    if (core == NULL || core->events == NULL) {
        return;
    }
    if (nd_timebase_update(core->timebase, nd_v85xxp_lptim_raw(),
                           timebase_source()) != 0) {
        (void)nd_rtc_post(core->events, EVT_CLOCK_FAULT, ND_WAKE_CLOCK_FAULT);
    }
    (void)nd_rtc_post(core->events, EVT_LPTIM_TICK, 0u);
}

int app_core_post_from_isr(nd_app_core_t *core, nd_rtc_event_type_t type,
                           uint32_t data)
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
    return core != NULL
        && nd_power_fsm_sleep_allowed(core->power,
                                      nd_rtc_events_empty(core->events));
}

void app_core_set_brownout_capture(nd_app_core_t *core,
                                   int (*capture)(void))
{
    if (core != NULL) {
        core->brownout_capture = capture;
    }
}

void app_core_set_save_hooks(nd_app_core_t *core,
                             int (*critical_save)(void),
                             void (*periodic_save)(void))
{
    if (core != NULL) {
        core->critical_save = critical_save;
        core->periodic_save = periodic_save;
    }
}
