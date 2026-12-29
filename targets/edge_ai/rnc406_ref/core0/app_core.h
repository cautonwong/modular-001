#ifndef ND_TARGETS_EDGE_AI_RNC406_REF_CORE0_APP_CORE_H
#define ND_TARGETS_EDGE_AI_RNC406_REF_CORE0_APP_CORE_H

#include <stddef.h>
#include <stdint.h>

#include "components/core/rt_events/nd_rt_events.h"
#include "components/core/rt_sched/nd_rt_sched.h"
#include "components/core/rt_timing/nd_jitter_hist.h"
#include "components/core/rt_timing/nd_rt_timing.h"

/* OS-free composition core: same object drives the bare-metal, FreeRTOS and
 * ThreadX images. The entry files own only the schedule. */
typedef struct nd_app_core nd_app_core_t;

nd_app_core_t *app_core_instance(void);
int app_init(void);
int app_poll_once(void);
void app_tick(void);
uint32_t app_received(void);
int app_ready(void);
uint32_t app_core_active_mask(const nd_app_core_t *core);
int app_core_rings_empty(const nd_app_core_t *core);
int app_core_sched_run(nd_app_core_t *core, uint32_t now_us,
                       uint32_t slice_us);
int app_core_latest_take(nd_app_core_t *core, uint32_t *value);
int app_core_jitter(const nd_app_core_t *core, nd_jitter_hist_t *out);
int app_core_timing(const nd_app_core_t *core, nd_rt_cycle_stats_t *cycle,
                    nd_rt_crit_stats_t *crit);
int app_core_wdog_ready_and_reset(nd_app_core_t *core,
                                   uint32_t *stalled_mask);
size_t app_core_diag_dump(nd_app_core_t *core, char *out, size_t cap);

#endif
