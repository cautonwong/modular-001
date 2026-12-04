#ifndef ND_TARGET_IDIS_IP_METER_APP_CORE_H
#define ND_TARGET_IDIS_IP_METER_APP_CORE_H

#include <stdint.h>

#include "domain/common/clock_timebase.h"
#include "domain/common/power_fsm.h"
#include "domain/common/rtc_event.h"

/* Zero-OS runtime core of the IDIS baremetal target. The SysTick handler
 * posts; the main loop drains one event per app_poll_once(). The state lives
 * in the target root context, not in a file-scope mutable global. */

typedef struct {
    nd_rtc_events_storage_t events_storage;
    nd_rtc_events_t *events;
    nd_power_fsm_storage_t power_storage;
    nd_power_fsm_t *power;
    nd_timebase_storage_t timebase_storage;
    nd_timebase_t *timebase;
    nd_power_effects_t last_effects;
    int (*brownout_capture)(void);
} nd_app_core_t;

nd_app_core_t *nd_idis_app_core(void);

void app_core_init(nd_app_core_t *core);
void app_core_tick_from_isr(nd_app_core_t *core);
int app_core_post_from_isr(nd_app_core_t *core, nd_rtc_event_type_t type,
                           uint32_t data);
int app_poll_once(nd_app_core_t *core);

nd_power_fsm_t *app_core_power(nd_app_core_t *core);
int app_core_rings_empty(const nd_app_core_t *core);
uint32_t app_core_now_ms(const nd_app_core_t *core);

/* Called once on EVT_BROWNOUT when the delta is not already pending. The
 * target starts the asynchronous EEPROM commit and holds ND_ACTIVE_STORAGE
 * until it completes. */
void app_core_set_brownout_capture(nd_app_core_t *core,
                                   int (*capture)(void));

#endif
