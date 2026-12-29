#include "targets/sensor/env_monitor/app/app_core.h"

#include <stddef.h>
#include <string.h>

#include "components/core/rt_timing/nd_cycle_counter.h"
#include "components/profiles/env_modbus/nd_env_modbus_table.h"

#define ENV_CPU_HZ 160000000u
#define ENV_PERIOD_US 10000u
#define ENV_STEP_BUDGET_US 1000u
#define ENV_ADS_MAX_STEPS 6u

static const nd_rt_task_desc_t env_tasks[] = {
    {
        .name = "env_sample",
        .period_us = ENV_PERIOD_US,
        .deadline_us = ENV_PERIOD_US,
        .declared_max_us = ENV_STEP_BUDGET_US,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
};

struct nd_env_monitor_app {
    nd_env_monitor_storage_t monitor_storage;
    nd_env_monitor_t *monitor;
    nd_ads1115_storage_t ads_storage;
    nd_ads1115_t *ads;
    nd_ssd1306_storage_t oled_storage;
    nd_ssd1306_t *oled;
    nd_rt_sched_storage_t sched_storage;
    nd_rt_sched_t *sched;
    nd_sample_block_storage_t sample_storage;
    nd_sample_block_ring_t *sample_ring;
    nd_jitter_hist_t jitter;
    nd_rt_cycle_stats_t cycle;
    nd_rt_crit_stats_t crit;
    nd_evt_latest_t alarm_latest;
    nd_progress_wdog_t wdog;
    nd_env_board_state_t *board;
    uint32_t seq;
    uint32_t runs;
    uint8_t oled_frame;
};

_Static_assert(sizeof(struct nd_env_monitor_app) <=
                   sizeof(nd_env_monitor_app_storage_t),
               "env monitor app storage too small");
_Static_assert(_Alignof(struct nd_env_monitor_app) <=
                   _Alignof(nd_env_monitor_app_storage_t),
               "env monitor app storage under-aligned");

nd_env_monitor_app_t *nd_env_monitor_app_init(
    nd_env_monitor_app_storage_t *storage,
    const nd_env_monitor_config_t *config, nd_env_board_state_t *board)
{
    struct nd_env_monitor_app *app;

    if (storage == NULL || config == NULL || board == NULL) {
        return NULL;
    }
    memset(storage, 0, sizeof(*storage));
    app = (struct nd_env_monitor_app *)(void *)storage;
    app->board = board;
    app->monitor = nd_env_monitor_init(&app->monitor_storage, config);
    app->ads = nd_ads1115_init(&app->ads_storage,
                               nd_env_board_ads_bus(board));
    app->oled = nd_ssd1306_init(&app->oled_storage,
                                nd_env_board_oled_bus(board));
    app->sched = nd_rt_sched_init(&app->sched_storage, env_tasks, 1u, 0u);
    app->sample_ring = nd_sample_block_init(&app->sample_storage, 8u,
                                            ND_SAMPLE_BLOCK_DROP_OLD);
    if (app->monitor == NULL || app->ads == NULL || app->oled == NULL
        || app->sched == NULL || app->sample_ring == NULL) {
        return NULL;
    }
    nd_jitter_hist_init(&app->jitter);
    nd_rt_cycle_stats_init(&app->cycle);
    nd_rt_crit_stats_init(&app->crit);
    nd_evt_latest_init(&app->alarm_latest);
    nd_progress_wdog_init(&app->wdog, 0x1u);
    app->oled_frame = 1u;
    return app;
}

static int env_sample(struct nd_env_monitor_app *app,
                      nd_env_monitor_input_t *input)
{
    int16_t value = 0;
    uint8_t tries = 0u;
    int rc = 0;

    if (nd_ads1115_start(app->ads, 0x48u, 0u, 1u, 4u) == NULL) {
        input->sample_valid = 0u;
        return -1;
    }
    while (tries < ENV_ADS_MAX_STEPS) {
        rc = nd_ads1115_step(app->ads, &value);
        tries++;
        if (rc != 0) {
            break;
        }
    }
    if (rc != 1) {
        input->sample_valid = 0u;
        return -1;
    }
    /* Integer Q-math: ADS1115 full scale +/-2048 maps to +/-16 degC around
     * 25 degC (125/16 millidegree per LSB). */
    input->temp_mc = 25000 + ((int32_t)value * 125) / 16;
    input->humidity_mp = 50000 + (int32_t)value * 10;
    input->pressure_mpa = 101325000 + (int32_t)value * 500;
    input->sample_valid = 1u;
    return 0;
}

int nd_env_monitor_app_step(nd_env_monitor_app_t *app, uint32_t now_us,
                            nd_env_monitor_status_t *status)
{
    struct nd_env_monitor_app *state = (struct nd_env_monitor_app *)app;
    nd_env_monitor_status_t local_status;
    nd_env_monitor_input_t input;
    nd_sample_block_desc_t desc;
    uint8_t line[8];
    uint32_t start_cycles, end_cycles, elapsed_us;
    uint32_t crit_start_cycles, crit_end_cycles;
    int task;

    if (state == NULL) {
        return -1;
    }
    task = nd_rt_sched_next(state->sched, now_us, ENV_STEP_BUDGET_US);
    if (task != 0) {
        return task == ND_RT_SCHED_NONE ? 1 : -1;
    }
    start_cycles = nd_cycle_counter_read();
    memset(&input, 0, sizeof(input));
    memset(&local_status, 0, sizeof(local_status));
    (void)env_sample(state, &input);
    (void)nd_env_monitor_step(state->monitor, &input, &local_status);
    desc.seq = state->seq;
    desc.timestamp_us = now_us;
    desc.buffer_addr = 0x20000000u + ((state->seq & 1u) * 0x400u);
    desc.sample_count = 1u;
    desc.sample_rate_hz = (uint16_t)(1000000u / ENV_PERIOD_US);
    desc.channel_id = 0u;
    desc.flags = (uint8_t)(local_status.alarm_mask != 0u ? 1u : 0u);
    desc.reserved = 0u;
    /* The 10 us critical section covers only the shared-state handoff;
     * bus I/O stays outside it. */
    crit_start_cycles = nd_cycle_counter_read();
    nd_rt_crit_enter(&state->crit, crit_start_cycles);
    nd_evt_latest_publish(&state->alarm_latest, local_status.alarm_mask);
    (void)nd_sample_block_isr_submit(state->sample_ring, &desc);
    crit_end_cycles = nd_cycle_counter_read();
    nd_rt_crit_exit(&state->crit, crit_end_cycles, ENV_CPU_HZ, 10u);
    if (state->oled_frame != 0u) {
        for (uint8_t i = 0u; i < 8u; i++) {
            line[i] = (uint8_t)(local_status.alarm_mask >> (i & 3u));
        }
        if (nd_ssd1306_start(state->oled, 0u, 0u, line, 8u) != NULL) {
            state->oled_frame = 0u;
        }
    }
    if (nd_ssd1306_step(state->oled) == 1) {
        state->oled_frame = 1u;
    }
    end_cycles = nd_cycle_counter_read();
    elapsed_us = nd_rt_cycles_to_us(end_cycles - start_cycles, ENV_CPU_HZ);
    nd_rt_cycle_record(&state->cycle, start_cycles, end_cycles, ENV_CPU_HZ,
                       ENV_STEP_BUDGET_US);
    nd_jitter_hist_record(&state->jitter, elapsed_us, ENV_STEP_BUDGET_US);
    nd_rt_sched_finish(state->sched, task, now_us, elapsed_us);
    nd_progress_wdog_heartbeat(&state->wdog, 0x1u);
    (void)nd_progress_wdog_ready_and_reset(&state->wdog, NULL);
    state->seq++;
    state->runs++;
    if (status != NULL) {
        *status = local_status;
    }
    return 0;
}

int nd_env_monitor_app_modbus_read(const nd_env_monitor_app_t *app,
                                   uint16_t reg_addr, uint16_t *value)
{
    const struct nd_env_monitor_app *state =
        (const struct nd_env_monitor_app *)app;
    return state == NULL ? -1
                         : nd_env_modbus_read(state->monitor, reg_addr, value);
}

int nd_env_monitor_app_modbus_write(nd_env_monitor_app_t *app,
                                    uint16_t reg_addr, uint16_t value)
{
    struct nd_env_monitor_app *state = (struct nd_env_monitor_app *)app;
    return state == NULL ? -1
                         : nd_env_modbus_write(state->monitor, reg_addr, value);
}

int nd_env_monitor_app_jitter(const nd_env_monitor_app_t *app,
                              nd_jitter_hist_t *out)
{
    const struct nd_env_monitor_app *state =
        (const struct nd_env_monitor_app *)app;
    if (state == NULL || out == NULL) {
        return -1;
    }
    *out = state->jitter;
    return 0;
}

int nd_env_monitor_app_take_sample(nd_env_monitor_app_t *app,
                                   nd_sample_block_desc_t *out_desc)
{
    struct nd_env_monitor_app *state = (struct nd_env_monitor_app *)app;
    return state == NULL ? 0
        : nd_sample_block_consumer_take(state->sample_ring, out_desc);
}

int nd_env_monitor_app_timing(const nd_env_monitor_app_t *app,
                              nd_rt_cycle_stats_t *cycle,
                              nd_rt_crit_stats_t *crit)
{
    const struct nd_env_monitor_app *state =
        (const struct nd_env_monitor_app *)app;
    if (state == NULL || cycle == NULL || crit == NULL) {
        return -1;
    }
    *cycle = state->cycle;
    *crit = state->crit;
    return 0;
}

int nd_env_monitor_app_latest_alarm(nd_env_monitor_app_t *app,
                                    uint32_t *value)
{
    struct nd_env_monitor_app *state = (struct nd_env_monitor_app *)app;
    return state == NULL ? 0
        : nd_evt_latest_consume(&state->alarm_latest, value);
}

size_t nd_env_monitor_app_diag_dump(nd_env_monitor_app_t *app, char *out,
                                    size_t cap)
{
    struct nd_env_monitor_app *state = (struct nd_env_monitor_app *)app;
    nd_sample_block_stats_t stats;
    nd_rt_queue_diag_t diag;

    if (state == NULL || out == NULL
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
