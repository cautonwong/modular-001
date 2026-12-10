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
    core->last_counter = nd_v85xxp_lptim_raw();
    (void)nd_timebase_update(core->timebase, core->last_counter,
                             timebase_source());
    core->last_effects = 0u;
}

void app_core_tick(nd_app_core_t *core)
{
    uint32_t counter;

    if (core == NULL || core->events == NULL) {
        return;
    }
    counter = nd_v85xxp_lptim_raw();
    if (counter == core->last_counter) {
        return;
    }
    core->last_counter = counter;
    if (nd_timebase_update(core->timebase, counter, timebase_source()) != 0) {
        (void)nd_rtc_post(core->events, EVT_CLOCK_FAULT, ND_WAKE_CLOCK_FAULT);
    }
    (void)nd_rtc_post(core->events, EVT_LPTIM_TICK, 0u);
}

/* Out of line: the RTC poll's event buffer (~220 B) was folded into the main
 * loop's frame through this one-call wrapper and charged to every path. */
int __attribute__((noinline)) app_poll_once(nd_app_core_t *core)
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

