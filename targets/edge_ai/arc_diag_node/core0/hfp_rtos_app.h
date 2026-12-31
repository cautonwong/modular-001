#ifndef HFP_RTOS_APP_H
#define HFP_RTOS_APP_H

#include <stddef.h>
#include <stdint.h>

#include "components/core/rt_events/nd_rt_events.h"
#include "components/core/rt_sched/nd_rt_sched.h"
#include "components/core/rt_timing/nd_jitter_hist.h"
#include "components/core/rt_timing/nd_rt_timing.h"
#include "domains/common/brownout_delta.h"
#include "domains/common/power_fsm.h"

/* Composition-root contract consumed by every target RTOS entry: the target
 * owns the app core; the entry owns only its native RTOS calls. */
#define APP_CORE_TASK_COUNT 3u
#define APP_CORE_TASK_BIT(task) (1u << (uint32_t)(task))
#define APP_CORE_TASK_REQUIRED_MASK ((1u << APP_CORE_TASK_COUNT) - 1u)

typedef struct nd_app_core nd_app_core_t;

nd_app_core_t *app_core_instance(void);
void app_init(void);
void app_tick(void);
int app_poll_once(nd_app_core_t *core);
uint32_t app_core_active_mask(const nd_app_core_t *core);
int app_core_rings_empty(const nd_app_core_t *core);
int app_core_sched_run(nd_app_core_t *core, uint32_t now_us,
                       uint32_t slice_us);
uint32_t app_core_now_us(const nd_app_core_t *core);
int app_core_wdog_ready_and_reset(nd_app_core_t *core,
                                  uint32_t *stalled_mask);
size_t app_core_diag_dump(nd_app_core_t *core, char *out, size_t cap);
nd_rt_sched_t *app_core_sched(nd_app_core_t *core);
const nd_jitter_hist_t *app_core_jitter(const nd_app_core_t *core);
const nd_rt_cycle_stats_t *app_core_cycles(const nd_app_core_t *core);
nd_evt_latest_t *app_core_latest(nd_app_core_t *core);
nd_power_fsm_t *app_core_power(nd_app_core_t *core);
int app_core_post_event(nd_app_core_t *core, int type, uint32_t data);
int app_core_npu_powered(const nd_app_core_t *core);
int app_core_ai_state(const nd_app_core_t *core);
const nd_brownout_delta_t *app_core_delta(const nd_app_core_t *core);

#endif
