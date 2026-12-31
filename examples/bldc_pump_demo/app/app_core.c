#include "examples/bldc_pump_demo/app/app_core.h"

#include <stddef.h>
#include <string.h>

static const nd_rt_task_desc_t pump_tasks[] = {
    {
        .name = "foc_loop",
        .period_us = 40u,
        .deadline_us = 40u,
        .declared_max_us = 20u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
};

struct nd_bldc_pump {
    nd_bldc_foc_storage_t foc_storage;
    nd_bldc_foc_t *foc;
    nd_pwm_adc_sync_storage_t pwm_storage;
    nd_pwm_adc_sync_t *pwm;
    nd_rt_sched_storage_t sched_storage;
    nd_rt_sched_t *sched;
    nd_sample_block_storage_t sample_storage;
    nd_sample_block_ring_t *sample_ring;
    nd_rt_cycle_stats_t cycle;
    nd_rt_crit_stats_t crit;
    nd_evt_latest_t fault_latest;
    nd_progress_wdog_t wdog;
    uint32_t seq;
    uint32_t runs;
};

_Static_assert(sizeof(struct nd_bldc_pump) <= sizeof(nd_bldc_pump_storage_t),
               "bldc pump storage too small");
_Static_assert(_Alignof(struct nd_bldc_pump) <= _Alignof(nd_bldc_pump_storage_t),
               "bldc pump storage under-aligned");

nd_bldc_pump_t *nd_bldc_pump_init(nd_bldc_pump_storage_t *storage,
                                  const nd_bldc_foc_config_t *foc_config,
                                  const nd_pwm_adc_sync_config_t *pwm_config)
{
    struct nd_bldc_pump *pump;
    if (storage == NULL || foc_config == NULL || pwm_config == NULL) {
        return NULL;
    }
    memset(storage, 0, sizeof(*storage));
    pump = (struct nd_bldc_pump *)(void *)storage;
    pump->foc = nd_bldc_foc_init(&pump->foc_storage, foc_config);
    pump->pwm = nd_pwm_adc_sync_init(&pump->pwm_storage, pwm_config);
    pump->sched = nd_rt_sched_init(&pump->sched_storage, pump_tasks, 1u, 0u);
    pump->sample_ring = nd_sample_block_init(&pump->sample_storage, 8u,
                                             ND_SAMPLE_BLOCK_DROP_OLD);
    if (pump->foc == NULL || pump->pwm == NULL || pump->sched == NULL
        || pump->sample_ring == NULL) {
        return NULL;
    }
    nd_rt_cycle_stats_init(&pump->cycle);
    nd_rt_crit_stats_init(&pump->crit);
    nd_evt_latest_init(&pump->fault_latest);
    nd_progress_wdog_init(&pump->wdog, 0x1u);
    return pump;
}

int nd_bldc_pump_step(nd_bldc_pump_t *pump,
                      const nd_bldc_foc_input_t *input, uint32_t now_us,
                      nd_bldc_foc_output_t *output)
{
    struct nd_bldc_pump *state = (struct nd_bldc_pump *)pump;
    nd_sample_block_desc_t desc;
    int task;
    if (state == NULL || input == NULL || output == NULL) {
        return -1;
    }
    task = nd_rt_sched_next(state->sched, now_us, 40u);
    if (task != 0) {
        return task == ND_RT_SCHED_NONE ? 1 : -1;
    }
    desc.seq = state->seq;
    desc.timestamp_us = now_us;
    desc.buffer_addr = 0x20000000u + ((state->seq & 1u) * 0x400u);
    desc.sample_count = 64u;
    desc.sample_rate_hz = 25000u;
    desc.channel_id = 0u;
    desc.flags = 0u;
    desc.reserved = 0u;
    (void)nd_sample_block_isr_submit(state->sample_ring, &desc);
#if defined(__arm__) || defined(__ARM_ARCH)
    const uint32_t cpu_hz = 150000000u;
#else
    const uint32_t cpu_hz = 1000000u;
#endif
    uint32_t start_cycles = nd_cycle_counter_read();
    nd_rt_crit_enter(&state->crit, start_cycles);
    int foc_result = nd_bldc_foc_step(state->foc, input, output);
    uint32_t end_cycles = nd_cycle_counter_read();
    nd_rt_crit_exit(&state->crit, end_cycles, cpu_hz, 5u);
    nd_rt_cycle_record(&state->cycle, start_cycles, end_cycles, cpu_hz, 40u);
    nd_rt_sched_finish(state->sched, task, now_us,
                       start_cycles == end_cycles ? 0u : 1u);
    if (foc_result != 0) {
        return -1;
    }
    int pwm_rc = 0;
    if (output->fault_mask != 0u) {
        pwm_rc = nd_pwm_adc_sync_trip_zero(state->pwm);
    } else if (nd_pwm_adc_sync_start(state->pwm, output->duty_u,
                                      output->duty_v, output->duty_w) != NULL) {
        pwm_rc = nd_pwm_adc_sync_step(state->pwm, NULL, NULL, NULL);
        if (pwm_rc == 0) {
            pwm_rc = nd_pwm_adc_sync_step(state->pwm, NULL, NULL, NULL);
        }
    }
    if (pwm_rc < 0) {
        return -1;
    }
    nd_evt_latest_publish(&state->fault_latest, output->fault_mask);
    nd_progress_wdog_heartbeat(&state->wdog, 0x1u);
    (void)nd_progress_wdog_ready_and_reset(&state->wdog, NULL);
    state->seq++;
    state->runs++;
    return 0;
}

int nd_bldc_pump_modbus_read(nd_bldc_pump_t *pump, uint16_t reg_addr,
                             uint16_t *value)
{
    struct nd_bldc_pump *state = (struct nd_bldc_pump *)pump;
    return state == NULL ? -1 : nd_drive_modbus_read(state->foc, reg_addr,
                                                     value);
}

int nd_bldc_pump_modbus_write(nd_bldc_pump_t *pump, uint16_t reg_addr,
                              uint16_t value,
                              const nd_bldc_foc_input_t *current_input)
{
    struct nd_bldc_pump *state = (struct nd_bldc_pump *)pump;
    int result;
    if (state == NULL) {
        return -1;
    }
    result = nd_drive_modbus_write(state->foc, reg_addr, value,
                                   current_input);
    if (result == 0 && reg_addr == ND_DRIVE_REG_CLEAR_FAULT && value != 0u) {
        (void)nd_pwm_adc_sync_clear_trip(state->pwm);
    }
    return result;
}

int nd_bldc_pump_take_sample(nd_bldc_pump_t *pump,
                             nd_sample_block_desc_t *out_desc)
{
    struct nd_bldc_pump *state = (struct nd_bldc_pump *)pump;
    return state == NULL ? 0
        : nd_sample_block_consumer_take(state->sample_ring, out_desc);
}

int nd_bldc_pump_take_latest(nd_bldc_pump_t *pump, uint32_t *value)
{
    struct nd_bldc_pump *state = (struct nd_bldc_pump *)pump;
    return state == NULL ? 0
        : nd_evt_latest_consume(&state->fault_latest, value);
}

int nd_bldc_pump_timing_stats(nd_bldc_pump_t *pump,
                              nd_rt_cycle_stats_t *cycle,
                              nd_rt_crit_stats_t *crit)
{
    struct nd_bldc_pump *state = (struct nd_bldc_pump *)pump;
    if (state == NULL || cycle == NULL || crit == NULL) {
        return -1;
    }
    *cycle = state->cycle;
    *crit = state->crit;
    return 0;
}

int nd_bldc_pump_pwm_tripped(nd_bldc_pump_t *pump)
{
    struct nd_bldc_pump *state = (struct nd_bldc_pump *)pump;
    return state == NULL ? 0 : nd_pwm_adc_sync_tripped(state->pwm);
}

size_t nd_bldc_pump_diag_dump(nd_bldc_pump_t *pump, char *out, size_t cap)
{
    struct nd_bldc_pump *state = (struct nd_bldc_pump *)pump;
    nd_sample_block_stats_t stats;
    nd_rt_queue_diag_t diag;
    if (state == NULL
        || nd_sample_block_stats(state->sample_ring, &stats) != 0) {
        return 0u;
    }
    diag.depth = stats.capacity;
    diag.current = stats.current;
    diag.high_watermark = stats.high_watermark;
    diag.rx = stats.rx;
    diag.dropped = stats.dropped;
    diag.coalesced = 0u;
    return nd_rt_diag_dump(out, cap, &diag, 1u, state->sched);
}
