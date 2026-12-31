#ifndef ND_TARGET_IDIS_SINGLE_APP_CORE_H
#define ND_TARGET_IDIS_SINGLE_APP_CORE_H

#include <stddef.h>
#include <stdint.h>

#include "components/core/rt_events/nd_rt_events.h"
#include "components/core/rt_sched/nd_rt_sched.h"
#include "domains/common/clock_timebase.h"
#include "domains/common/power_fsm.h"
#include "domains/common/rtc_event.h"

/* Zero-OS runtime core of the IDIS single target. The SysTick or RTOS tick
 * posts; the main loop admits scheduled tasks through nd_rt_sched. This file
 * has no OS header and no OS symbol: bare metal and FreeRTOS both drive it. */

typedef struct nd_store_queue nd_store_queue_t;

enum {
    APP_CORE_TASK_EVENTS_POLL = 0,
    APP_CORE_TASK_STORAGE_STEP = 1,
    APP_CORE_TASK_METER_PERIODIC = 2,
    APP_CORE_TASK_COUNT = 3
};
#define APP_CORE_TASK_BIT(task) (1u << (uint32_t)(task))
#define APP_CORE_TASK_REQUIRED_MASK ((1u << APP_CORE_TASK_COUNT) - 1u)

typedef struct {
    nd_rtc_events_storage_t events_storage;
    nd_rtc_events_t *events;
    nd_power_fsm_storage_t power_storage;
    nd_power_fsm_t *power;
    nd_timebase_storage_t timebase_storage;
    nd_timebase_t *timebase;
    nd_rt_sched_storage_t sched_storage;
    nd_rt_sched_t *sched;
    nd_progress_wdog_t wdog;
    nd_evt_latest_t latest;
    nd_store_queue_t *store_queue;
    nd_power_effects_t last_effects;
    /* Runtime-owned persistence. The bare-metal entry installs the direct
     * writers; the FreeRTOS entry installs its worker queue requests. */
    int (*critical_save)(void);
    void (*periodic_save)(void);
    int (*brownout_capture)(void);
} nd_app_core_t;

void app_core_init(nd_app_core_t *core);
void app_core_bind_store_queue(nd_app_core_t *core, nd_store_queue_t *queue);
void app_core_tick_from_isr(nd_app_core_t *core);
int app_core_post_from_isr(nd_app_core_t *core, nd_rtc_event_type_t type,
                           uint32_t data);
int app_poll_once(nd_app_core_t *core);
/* Drains one RTC event immediately when the rings are non-empty, then runs
 * the due tasks admitted by nd_rt_sched within slice_us. Returns the number
 * of executed scheduled tasks, 0 when none, -1 on invalid arguments. */
int app_core_sched_run(nd_app_core_t *core, uint32_t now_us,
                       uint32_t slice_us);
uint32_t app_core_now_us(const nd_app_core_t *core);
int app_core_wdog_ready_and_reset(nd_app_core_t *core, uint32_t *stalled_mask);
size_t app_core_diag_dump(nd_app_core_t *core, char *out, size_t cap);

nd_power_fsm_t *app_core_power(nd_app_core_t *core);
int app_core_rings_empty(const nd_app_core_t *core);
uint32_t app_core_now_ms(const nd_app_core_t *core);

/* Sleep vote: active_mask == 0, no pending brownout delta, every event ring
 * empty, and the async store queue idle. The entries may enter WFI / Tickless
 * Idle only when this is 1. */
int app_core_can_sleep(const nd_app_core_t *core);

/* Called once on EVT_BROWNOUT when the delta is not already pending. The
 * target starts the asynchronous EEPROM commit and holds ND_ACTIVE_STORAGE
 * until it completes. */
void app_core_set_brownout_capture(nd_app_core_t *core,
                                   int (*capture)(void));
void app_core_set_save_hooks(nd_app_core_t *core,
                             int (*critical_save)(void),
                             void (*periodic_save)(void));

/* Strongly provided by the product wiring; the weak no-op keeps standalone
 * app_core host tests linkable without a product meter. */
void idis_app_meter_periodic(void);

#endif
