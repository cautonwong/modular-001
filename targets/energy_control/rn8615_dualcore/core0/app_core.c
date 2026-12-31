#include "hfp_rtos_app.h"

#include <stddef.h>
#include <string.h>

#include "components/core/rt_events/nd_rt_events.h"
#include "components/core/rt_sched/nd_rt_sched.h"
#include "components/core/rt_timing/nd_cycle_counter.h"
#include "components/core/rt_timing/nd_jitter_hist.h"
#include "components/core/rt_timing/nd_rt_timing.h"
#include "components/ipc/amp/dualcore.h"
#include "domains/common/power_fsm.h"
#include "targets/energy_control/rn8615_dualcore/board/board.h"

#define TELEMETRY_TICK 100u
#define CONSOLE_LINE_MAX 32u
#define APP_CORE_CPU_HZ 16000000u
#define APP_CORE_LOOP_PERIOD_US 10000u
#define APP_CORE_SLICE_US 10000u
#define APP_CORE_CRIT_BUDGET_US 20u

#define APP_CORE_TASK_COUNT 3u
#define APP_CORE_TASK_IPC_MAILBOX 0
#define APP_CORE_TASK_CONSOLE_POLL 1
#define APP_CORE_TASK_POWER_BROWNOUT 2
#define APP_CORE_TASK_BIT(task) (1u << (uint32_t)(task))
#define APP_CORE_TASK_REQUIRED_MASK 0x7u

static const nd_rt_task_desc_t app_core_tasks[APP_CORE_TASK_COUNT] = {
    {
        .name = "IPC_MAILBOX",
        .period_us = APP_CORE_LOOP_PERIOD_US,
        .deadline_us = 20000u,
        .declared_max_us = 200u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
    {
        .name = "CONSOLE_POLL",
        .period_us = APP_CORE_LOOP_PERIOD_US,
        .deadline_us = 20000u,
        .declared_max_us = 100u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
    {
        .name = "POWER_BROWNOUT",
        .period_us = APP_CORE_LOOP_PERIOD_US,
        .deadline_us = 20000u,
        .declared_max_us = 100u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
};

struct nd_app_core {
    nd_power_fsm_storage_t power_storage;
    nd_power_fsm_t *power;
    nd_amp_ipc_t *ipc;
    nd_rt_sched_storage_t sched_storage;
    nd_rt_sched_t *sched;
    nd_progress_wdog_t wdog;
    nd_evt_latest_t latest;
    nd_jitter_hist_t jitter;
    nd_rt_cycle_stats_t cycle;
    nd_rt_crit_stats_t crit;
    uint32_t tick;
    uint32_t seq;
    uint32_t threshold_ma;
    uint32_t telemetry;
    uint32_t trips;
    uint32_t ipc_tx_ok;
    uint32_t ipc_tx_dropped;
    uint32_t ipc_rx_count;
    uint32_t ipc_tx_high_watermark;
    uint32_t ipc_rx_high_watermark;
    uint32_t last_effects;
    uint8_t lvd;
    char console_line[CONSOLE_LINE_MAX];
    uint32_t console_fill;
};

/* The composition root owns the one instance; no shared mutable domain
 * object and no pointer is placed in the shared SRAM blob. */
static struct nd_app_core core;

static int rings_empty(const struct nd_app_core *app)
{
    return app->ipc == NULL
           || (nd_amp_core0_to_core1_count(app->ipc) == 0u
               && nd_amp_core1_to_core0_count(app->ipc) == 0u);
}

static void sample_queue_watermarks(struct nd_app_core *app)
{
    uint32_t tx_count;
    uint32_t rx_count;

    if (app->ipc == NULL) {
        return;
    }
    tx_count = nd_amp_core0_to_core1_count(app->ipc);
    rx_count = nd_amp_core1_to_core0_count(app->ipc);
    if (tx_count > app->ipc_tx_high_watermark) {
        app->ipc_tx_high_watermark = tx_count;
    }
    if (rx_count > app->ipc_rx_high_watermark) {
        app->ipc_rx_high_watermark = rx_count;
    }
}

static int send_kind(struct nd_app_core *app, uint16_t kind, int32_t value)
{
    nd_ipc_msg_t message;
    int rc;

    if (app->ipc == NULL) {
        return -1;
    }
    memset(&message, 0, sizeof(message));
    message.kind = kind;
    message.value = value;
    message.stamp = board_monotonic_ticks();
    message.seq = app->seq++;
    rc = nd_amp_core0_send(app->ipc, &message);
    if (rc == 0) {
        app->ipc_tx_ok++;
    } else {
        app->ipc_tx_dropped++;
    }
    sample_queue_watermarks(app);
    return rc;
}

static void send_policy(struct nd_app_core *app)
{
    (void)send_kind(app, BOARD_IPC_POLICY, (int32_t)app->threshold_ma);
}

static void print_status(const struct nd_app_core *app)
{
    board_console_write("rn8615 core0 state=");
    switch (nd_power_fsm_state(app->power)) {
    case ND_POWER_RUN_FULL: board_console_write("RUN_FULL"); break;
    case ND_POWER_RUN_LOW_POWER: board_console_write("RUN_LOW_POWER"); break;
    case ND_POWER_BROWNOUT_SAVING: board_console_write("BROWNOUT"); break;
    default: board_console_write("DEEP_SLEEP"); break;
    }
    board_console_write("\r\n");
}

nd_app_core_t *app_core_instance(void)
{
    return (nd_app_core_t *)&core;
}

void app_init(void)
{
    memset(&core, 0, sizeof(core));
    nd_cycle_counter_init();
    core.power = nd_power_fsm_init(&core.power_storage);
    core.threshold_ma = BOARD_DEFAULT_TRIP_MA;
    core.sched = nd_rt_sched_init(&core.sched_storage, app_core_tasks,
                                  APP_CORE_TASK_COUNT, 0u);
    nd_progress_wdog_init(&core.wdog, APP_CORE_TASK_REQUIRED_MASK);
    nd_evt_latest_init(&core.latest);
    nd_jitter_hist_init(&core.jitter);
    nd_rt_cycle_stats_init(&core.cycle);
    nd_rt_crit_stats_init(&core.crit);
    if (core.power != NULL) {
        (void)nd_power_fsm_hold(core.power, ND_ACTIVE_IPC);
    }
    board_console_write("\r\n");
    board_console_write(BOARD_ID);
    board_console_write(" core0\r\n");
    core.ipc = nd_amp_ipc_init(&board_shared_ipc);
    if (core.ipc == NULL) {
        board_console_write("amp ipc init failed\r\n");
        return;
    }
    (void)nd_amp_release_core1(core.ipc);
    if (board_core1_release() != 0) {
        board_console_write("core1 release not confirmed\r\n");
    }
}

void app_tick(void)
{
    core.tick++;
}

static void poll_console(struct nd_app_core *app)
{
    uint8_t byte;

    while (board_console_read_byte(&byte) == 1) {
        if (byte == '\r' || byte == '\n') {
            if (app->console_fill == 1u && app->console_line[0] == 't') {
                app->threshold_ma = app->threshold_ma == BOARD_DEFAULT_TRIP_MA
                                        ? BOARD_DEFAULT_TRIP_MA / 2u
                                        : BOARD_DEFAULT_TRIP_MA;
                send_policy(app);
                board_console_write("policy ");
                board_console_write(app->threshold_ma == BOARD_DEFAULT_TRIP_MA
                                        ? "60000\r\n" : "30000\r\n");
            } else if (app->console_fill == 1u
                       && app->console_line[0] == '?') {
                print_status(app);
            }
            app->console_fill = 0u;
            continue;
        }
        if (app->console_fill < CONSOLE_LINE_MAX) {
            app->console_line[app->console_fill++] = (char)byte;
        }
    }
}

static void poll_ipc(struct nd_app_core *app)
{
    nd_ipc_msg_t message;

    if (app->ipc == NULL) {
        return;
    }
    sample_queue_watermarks(app);
    while (nd_amp_core0_recv(app->ipc, &message) == 1) {
        app->ipc_rx_count++;
        if (message.kind == BOARD_IPC_TRIP) {
            app->trips++;
            board_console_write("trip event\r\n");
        } else if (message.kind == BOARD_IPC_TELEMETRY) {
            app->telemetry++;
        }
    }
    if (nd_rn8615_mailbox_core0_pending() != 0) {
        nd_rn8615_mailbox_core0_ack();
    }
}

static int poll_lvd(struct nd_app_core *app)
{
    int active;
    nd_power_event_t event;
    nd_power_effects_t effects;
    uint32_t crit_start;
    uint32_t crit_end;

    if (app->power == NULL) {
        return 0;
    }
    active = board_lvd_active();
    if ((uint8_t)active == app->lvd) {
        return 0;
    }
    app->lvd = (uint8_t)active;
    event.kind = active ? ND_POWER_EVENT_BROWNOUT
                        : ND_POWER_EVENT_LVD_CLEARED;
    event.value = active ? ND_WAKE_BROWNOUT : 0u;
    crit_start = nd_cycle_counter_read();
    nd_rt_crit_enter(&app->crit, crit_start);
    nd_evt_latest_publish(&app->latest, (uint32_t)event.kind);
    crit_end = nd_cycle_counter_read();
    nd_rt_crit_exit(&app->crit, crit_end, APP_CORE_CPU_HZ,
                    APP_CORE_CRIT_BUDGET_US);
    effects = nd_power_fsm_dispatch(app->power, &event, rings_empty(app));
    if (active && (effects & ND_POWER_EFFECT_COMMIT_DELTA) != 0u) {
        nd_power_event_t commit;

        commit.kind = ND_POWER_EVENT_DELTA_COMMITTED;
        commit.value = 0u;
        effects |= nd_power_fsm_dispatch(app->power, &commit,
                                         rings_empty(app));
    }
    app->last_effects = effects;
    return 1;
}

static int app_core_run_task(struct nd_app_core *app, int task)
{
    switch (task) {
    case APP_CORE_TASK_IPC_MAILBOX:
        poll_ipc(app);
        if (app->tick != 0u && app->tick % TELEMETRY_TICK == 0u) {
            send_policy(app);
        }
        return 0;
    case APP_CORE_TASK_CONSOLE_POLL:
        poll_console(app);
        return 0;
    case APP_CORE_TASK_POWER_BROWNOUT:
        (void)poll_lvd(app);
        return 0;
    default:
        return 0;
    }
}

int app_core_sched_run(nd_app_core_t *app, uint32_t now_us, uint32_t slice_us)
{
    struct nd_app_core *state = (struct nd_app_core *)(void *)app;
    int ran = 0;
    uint32_t ran_mask = 0u;

    if (state == NULL || state->sched == NULL) {
        return -1;
    }
    /* LVD brownout never waits for the periodic POWER_BROWNOUT slot: it is
     * drained before any scheduler cadence check and gives the watchdog the
     * POWER_BROWNOUT progress bit. */
    if (poll_lvd(state) != 0) {
        nd_progress_wdog_heartbeat(
            &state->wdog,
            APP_CORE_TASK_BIT(APP_CORE_TASK_POWER_BROWNOUT));
    }
    while (ran < (int)APP_CORE_TASK_COUNT) {
        int task = nd_rt_sched_next(state->sched, now_us, slice_us);
        const nd_rt_task_desc_t *desc;
        uint32_t start_cycles;
        uint32_t end_cycles;
        uint32_t elapsed_us;
        uint32_t budget_us;

        if (task == ND_RT_SCHED_NONE) {
            break;
        }
        if ((ran_mask & APP_CORE_TASK_BIT(task)) != 0u) {
            nd_rt_sched_finish(state->sched, task, now_us, 0u);
            break;
        }
        desc = nd_rt_sched_task_desc(state->sched, (uint32_t)task);
        budget_us = desc != NULL ? desc->declared_max_us
                                 : APP_CORE_CRIT_BUDGET_US;
        start_cycles = nd_cycle_counter_read();
        (void)app_core_run_task(state, task);
        end_cycles = nd_cycle_counter_read();
        elapsed_us = nd_rt_cycles_to_us(end_cycles - start_cycles,
                                        APP_CORE_CPU_HZ);
        nd_rt_cycle_record(&state->cycle, start_cycles, end_cycles,
                           APP_CORE_CPU_HZ, budget_us);
        nd_jitter_hist_record(&state->jitter, elapsed_us,
                              APP_CORE_LOOP_PERIOD_US);
        nd_rt_sched_finish(state->sched, task, now_us + elapsed_us,
                           elapsed_us);
        nd_progress_wdog_heartbeat(&state->wdog,
                                   APP_CORE_TASK_BIT(task));
        ran_mask |= APP_CORE_TASK_BIT(task);
        ran++;
        {
            uint32_t charge_us = elapsed_us > budget_us ? elapsed_us
                                                        : budget_us;

            if (charge_us >= slice_us) {
                break;
            }
            slice_us -= charge_us;
        }
    }
    return ran;
}

int app_poll_once(nd_app_core_t *app)
{
    int ran;
    uint32_t now_us;

    (void)app;
    if (core.sched == NULL) {
        return -1;
    }
    now_us = (core.tick > 0u ? core.tick - 1u : 0u) * APP_CORE_LOOP_PERIOD_US;
    ran = app_core_sched_run((nd_app_core_t *)&core, now_us,
                             APP_CORE_SLICE_US);
    if (ran < 0) {
        return ran;
    }
    if (nd_progress_wdog_ready_and_reset(&core.wdog, NULL) != 0) {
        board_watchdog_kick();
    }
    return 0;
}

uint32_t app_core_active_mask(const nd_app_core_t *app)
{
    (void)app;
    return core.power == NULL ? 0u : nd_power_fsm_mask(core.power);
}

int app_core_rings_empty(const nd_app_core_t *app)
{
    (void)app;
    return rings_empty(&core);
}

int app_core_power_state(const nd_app_core_t *app)
{
    const struct nd_app_core *state =
        (const struct nd_app_core *)(const void *)app;

    if (state == NULL) {
        return (int)ND_POWER_RUN_FULL;
    }
    return (int)nd_power_fsm_state(state->power);
}

int app_core_latest_take(nd_app_core_t *app, uint32_t *value)
{
    struct nd_app_core *state = (struct nd_app_core *)(void *)app;

    if (state == NULL || value == NULL) {
        return 0;
    }
    return nd_evt_latest_consume(&state->latest, value);
}

int app_core_jitter(const nd_app_core_t *app, nd_jitter_hist_t *out)
{
    const struct nd_app_core *state =
        (const struct nd_app_core *)(const void *)app;

    if (state == NULL || out == NULL) {
        return -1;
    }
    *out = state->jitter;
    return 0;
}

int app_core_timing(const nd_app_core_t *app, nd_rt_cycle_stats_t *cycle,
                    nd_rt_crit_stats_t *crit)
{
    const struct nd_app_core *state =
        (const struct nd_app_core *)(const void *)app;

    if (state == NULL || cycle == NULL || crit == NULL) {
        return -1;
    }
    *cycle = state->cycle;
    *crit = state->crit;
    return 0;
}

int app_core_wdog_ready_and_reset(nd_app_core_t *app, uint32_t *stalled_mask)
{
    struct nd_app_core *state = (struct nd_app_core *)(void *)app;

    if (stalled_mask != NULL) {
        *stalled_mask = 0u;
    }
    return state == NULL ? 0
                         : nd_progress_wdog_ready_and_reset(&state->wdog,
                                                            stalled_mask);
}

#if defined(__GNUC__) || defined(__clang__)
#if defined(__has_attribute) && __has_attribute(retain)
__attribute__((used, retain))
#else
__attribute__((used))
#endif
#endif
size_t app_core_diag_dump(nd_app_core_t *app, char *out, size_t cap)
{
    struct nd_app_core *state = (struct nd_app_core *)(void *)app;
    nd_rt_queue_diag_t queues[2];
    uint32_t tx_current;
    uint32_t rx_current;

    if (state == NULL || out == NULL) {
        return 0u;
    }
    sample_queue_watermarks(state);
    tx_current = state->ipc != NULL
                     ? nd_amp_core0_to_core1_count(state->ipc) : 0u;
    rx_current = state->ipc != NULL
                     ? nd_amp_core1_to_core0_count(state->ipc) : 0u;
    queues[0].depth = ND_AMP_IPC_RING_CAPACITY;
    queues[0].current = tx_current;
    queues[0].high_watermark = state->ipc_tx_high_watermark;
    queues[0].rx = state->ipc_tx_ok;
    queues[0].dropped = state->ipc_tx_dropped;
    queues[0].coalesced = 0u;
    queues[1].depth = ND_AMP_IPC_RING_CAPACITY;
    queues[1].current = rx_current;
    queues[1].high_watermark = state->ipc_rx_high_watermark;
    queues[1].rx = state->ipc_rx_count;
    queues[1].dropped = 0u;
    queues[1].coalesced = 0u;
    return nd_rt_diag_dump(out, cap, queues, 2u, state->sched);
}
