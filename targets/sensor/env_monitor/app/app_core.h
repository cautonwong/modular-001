#ifndef ND_TARGET_SENSOR_ENV_MONITOR_APP_CORE_H
#define ND_TARGET_SENSOR_ENV_MONITOR_APP_CORE_H

#include <stddef.h>
#include <stdint.h>

#include "components/core/rt_events/nd_rt_events.h"
#include "components/core/rt_sched/nd_rt_sched.h"
#include "components/core/rt_timing/nd_jitter_hist.h"
#include "components/core/rt_timing/nd_rt_timing.h"
#include "components/core/sample_block/nd_sample_block.h"
#include "domains/sensor/env_monitor.h"
#include "targets/sensor/env_monitor/board/env_board.h"

#define ND_ENV_MONITOR_APP_STORAGE_BYTES 2560u

typedef union {
    uint64_t align;
    uint8_t bytes[ND_ENV_MONITOR_APP_STORAGE_BYTES];
} nd_env_monitor_app_storage_t;

typedef struct nd_env_monitor_app nd_env_monitor_app_t;

nd_env_monitor_app_t *nd_env_monitor_app_init(
    nd_env_monitor_app_storage_t *storage,
    const nd_env_monitor_config_t *config, nd_env_board_state_t *board);
/* Returns 0 when the 10 ms task ran, 1 when not due, -1 on invalid args. */
int nd_env_monitor_app_step(nd_env_monitor_app_t *app, uint32_t now_us,
                            nd_env_monitor_status_t *status);
int nd_env_monitor_app_modbus_read(const nd_env_monitor_app_t *app,
                                   uint16_t reg_addr, uint16_t *value);
int nd_env_monitor_app_modbus_write(nd_env_monitor_app_t *app,
                                    uint16_t reg_addr, uint16_t value);
int nd_env_monitor_app_jitter(const nd_env_monitor_app_t *app,
                              nd_jitter_hist_t *out);
int nd_env_monitor_app_take_sample(nd_env_monitor_app_t *app,
                                   nd_sample_block_desc_t *out_desc);
int nd_env_monitor_app_timing(const nd_env_monitor_app_t *app,
                              nd_rt_cycle_stats_t *cycle,
                              nd_rt_crit_stats_t *crit);
int nd_env_monitor_app_latest_alarm(nd_env_monitor_app_t *app,
                                    uint32_t *value);
size_t nd_env_monitor_app_diag_dump(nd_env_monitor_app_t *app, char *out,
                                    size_t cap);

#endif
