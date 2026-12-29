#ifndef ND_TARGET_DRIVE_BLDC_PUMP_APP_CORE_H
#define ND_TARGET_DRIVE_BLDC_PUMP_APP_CORE_H

#include <stddef.h>
#include <stdint.h>

#include "components/core/rt_events/nd_rt_events.h"
#include "components/core/rt_sched/nd_rt_sched.h"
#include "components/core/rt_timing/nd_rt_timing.h"
#include "components/core/sample_block/nd_sample_block.h"
#include "components/profiles/drive_pump/nd_drive_modbus_table.h"
#include "domains/drive/bldc_foc.h"
#include "infra/drivers/drive/pwm_adc_sync/pwm_adc_sync.h"

#define ND_BLDC_PUMP_STORAGE_BYTES 2048u

typedef union {
    uint64_t align;
    uint8_t bytes[ND_BLDC_PUMP_STORAGE_BYTES];
} nd_bldc_pump_storage_t;

typedef struct nd_bldc_pump nd_bldc_pump_t;

nd_bldc_pump_t *nd_bldc_pump_init(nd_bldc_pump_storage_t *storage,
                                  const nd_bldc_foc_config_t *foc_config,
                                  const nd_pwm_adc_sync_config_t *pwm_config);
/* Returns 0 when the 40 us task ran, 1 when not due, -1 on invalid args. */
int nd_bldc_pump_step(nd_bldc_pump_t *pump,
                      const nd_bldc_foc_input_t *input, uint32_t now_us,
                      nd_bldc_foc_output_t *output);
int nd_bldc_pump_modbus_read(nd_bldc_pump_t *pump, uint16_t reg_addr,
                             uint16_t *value);
int nd_bldc_pump_modbus_write(nd_bldc_pump_t *pump, uint16_t reg_addr,
                              uint16_t value,
                              const nd_bldc_foc_input_t *current_input);
int nd_bldc_pump_take_sample(nd_bldc_pump_t *pump,
                             nd_sample_block_desc_t *out_desc);
int nd_bldc_pump_take_latest(nd_bldc_pump_t *pump, uint32_t *value);
int nd_bldc_pump_timing_stats(nd_bldc_pump_t *pump,
                              nd_rt_cycle_stats_t *cycle,
                              nd_rt_crit_stats_t *crit);
int nd_bldc_pump_pwm_tripped(nd_bldc_pump_t *pump);
size_t nd_bldc_pump_diag_dump(nd_bldc_pump_t *pump, char *out, size_t cap);

#endif
