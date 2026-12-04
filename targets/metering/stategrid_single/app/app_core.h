#ifndef ND_TARGET_STATEGRID_APP_CORE_H
#define ND_TARGET_STATEGRID_APP_CORE_H

#include <stdint.h>

#include "domains/common/clock_timebase.h"
#include "domains/common/power_fsm.h"
#include "domains/common/rtc_event.h"

/* Caller-owned zero-OS runtime state; the stategrid context holds it. */

typedef struct {
    nd_rtc_events_storage_t events_storage;
    nd_rtc_events_t *events;
    nd_power_fsm_storage_t power_storage;
    nd_power_fsm_t *power;
    nd_timebase_storage_t timebase_storage;
    nd_timebase_t *timebase;
    uint32_t last_counter;
    nd_power_effects_t last_effects;
} nd_app_core_t;

void app_core_init(nd_app_core_t *core);
void app_core_tick(nd_app_core_t *core);
int app_poll_once(nd_app_core_t *core);

nd_power_fsm_t *app_core_power(nd_app_core_t *core);
int app_core_rings_empty(const nd_app_core_t *core);
uint32_t app_core_now_ms(const nd_app_core_t *core);

#endif
