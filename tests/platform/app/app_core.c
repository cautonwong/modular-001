#include "hfp_rtos_app.h"

#include <stddef.h>

#include "components/core/fifo/fifo.h"
#include "domains/common/clock_timebase.h"
#include "domains/common/power_fsm.h"
#include "domains/common/rtc_event.h"

#include "soc_port.h"

struct nd_app_core {
    nd_rtc_events_storage_t events_storage;
    nd_rtc_events_t *events;
    nd_power_fsm_storage_t power_storage;
    nd_power_fsm_t *power;
    nd_timebase_storage_t timebase_storage;
    nd_timebase_t *timebase;
    struct fifo_t fifo;
    uint8_t fifo_storage[8];
    uint32_t handled;
};

/* The composition root owns the one instance; this file is not shared code. */
static nd_app_core_t core;

static nd_timebase_source_t source(void)
{
    return soc_lptim_is_lse() ? ND_TIMEBASE_SOURCE_LSE : ND_TIMEBASE_SOURCE_RC;
}

static int handle(const nd_rtc_event_t *event, void *ctx)
{
    nd_app_core_t *app = ctx;

    app->handled++;
    if (event->type == EVT_BROWNOUT) {
        nd_power_event_t power = { ND_POWER_EVENT_BROWNOUT, 0u };
        (void)nd_power_fsm_dispatch(app->power, &power,
                                    nd_rtc_events_empty(app->events));
    }
    return 0;
}

void app_init(void)
{
    core.events = nd_rtc_events_init(&core.events_storage,
                                     ND_RTC_P0_CAPACITY, ND_RTC_P1_CAPACITY,
                                     ND_RTC_P2_CAPACITY);
    core.power = nd_power_fsm_init(&core.power_storage);
    core.timebase = nd_timebase_init(&core.timebase_storage, source(),
                                     SOC_LPTIM_BITS);
    fifoBuf_init(&core.fifo, core.fifo_storage, sizeof(core.fifo_storage));
    (void)nd_timebase_update(core.timebase, soc_lptim_raw(), source());
}

void app_tick(void)
{
    (void)nd_timebase_update(core.timebase, soc_lptim_raw(), source());
    (void)nd_rtc_post(core.events, EVT_LPTIM_TICK,
                      nd_timebase_ms(core.timebase));
    (void)fifoBuf_putByte(&core.fifo, 1u);
}

int app_poll_once(nd_app_core_t *app)
{
    int worked;

    if (app == NULL) {
        return 0;
    }
    worked = nd_rtc_poll_once(app->events, handle, app);
    if (fifoBuf_getByte(&app->fifo) >= 0) {
        worked = 1;
    }
    return worked;
}

nd_app_core_t *app_core_instance(void)
{
    return &core;
}

uint32_t app_core_active_mask(const nd_app_core_t *app)
{
    return app != NULL ? nd_power_fsm_mask(app->power) : 0u;
}

int app_core_rings_empty(const nd_app_core_t *app)
{
    return app != NULL ? nd_rtc_events_empty(app->events) : 1;
}
