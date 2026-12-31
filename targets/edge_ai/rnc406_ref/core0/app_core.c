#include "app_core.h"

#include <stddef.h>
#include <string.h>

#include "board/board.h"
#include "common/shared_ipc.h"
#include "components/core/rt_events/nd_rt_events.h"
#include "components/core/rt_sched/nd_rt_sched.h"
#include "components/core/rt_timing/nd_cycle_counter.h"
#include "components/core/rt_timing/nd_jitter_hist.h"
#include "components/core/rt_timing/nd_rt_timing.h"
#include "components/ipc/amp/dualcore.h"

#define APP_CORE_CPU_HZ 16000000u
#define APP_CORE_LOOP_PERIOD_US 10000u
#define APP_CORE_SLICE_US 10000u
#define APP_CORE_CRIT_BUDGET_US 20u
#define APP_CORE_HEARTBEAT_KIND 1u

#define APP_CORE_TASK_COUNT 2u
#define APP_CORE_TASK_IPC_MAILBOX 0
#define APP_CORE_TASK_HEARTBEAT_TX 1
#define APP_CORE_TASK_BIT(task) (1u << (uint32_t)(task))
#define APP_CORE_TASK_REQUIRED_MASK 0x3u

static const nd_rt_task_desc_t app_core_tasks[APP_CORE_TASK_COUNT] = {
    {
        .name = "IPC_MAILBOX",
        .period_us = APP_CORE_LOOP_PERIOD_US,
        .deadline_us = 20000u,
        .declared_max_us = 100u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
    {
        .name = "HEARTBEAT_TX",
        .period_us = APP_CORE_LOOP_PERIOD_US,
        .deadline_us = 20000u,
        .declared_max_us = 100u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
};

/* One composition-root state aggregate for the OS-free core. */
struct nd_app_core {
    nd_amp_ipc_t *ipc;
    nd_rt_sched_storage_t sched_storage;
    nd_rt_sched_t *sched;
    nd_progress_wdog_t wdog;
    nd_evt_latest_t latest;
    nd_jitter_hist_t jitter;
    nd_rt_cycle_stats_t cycle;
    nd_rt_crit_stats_t crit;
    uint32_t sequence;
    uint32_t received;
    uint32_t tick;
    uint32_t ipc_tx_ok;
    uint32_t ipc_tx_dropped;
    uint32_t ipc_rx_count;
    uint32_t ipc_tx_high_watermark;
    uint32_t ipc_rx_high_watermark;
    int ready;
};

static struct nd_app_core s_app;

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

int app_init(void)
{
    if (s_app.ready) {
        return 0;
    }
    memset(&s_app, 0, sizeof(s_app));
    nd_cycle_counter_init();
    board_init();
    s_app.ipc = nd_amp_ipc_init(&s_shared_ipc);
    if (s_app.ipc == NULL) {
        return -1;
    }
    s_app.sched = nd_rt_sched_init(&s_app.sched_storage, app_core_tasks,
                                   APP_CORE_TASK_COUNT, 0u);
    if (s_app.sched == NULL) {
        return -1;
    }
    nd_progress_wdog_init(&s_app.wdog, APP_CORE_TASK_REQUIRED_MASK);
    nd_evt_latest_init(&s_app.latest);
    nd_jitter_hist_init(&s_app.jitter);
    nd_rt_cycle_stats_init(&s_app.cycle);
    nd_rt_crit_stats_init(&s_app.crit);
    /* Power the peer domain, then publish the software release flag. */
    if (nd_rnc406_release_core1() != 0) {
        return -2;
    }
    if (nd_amp_release_core1(s_app.ipc) != 0) {
        return -3;
    }
    (void)nd_rnc406_wdt_start(BOARD_WDT_MS);
    s_app.ready = 1;
    return 0;
}

void app_tick(void)
{
    if (!s_app.ready) {
        return;
    }
    s_app.tick++;
}

static void poll_ipc(struct nd_app_core *app)
{
    nd_ipc_msg_t message;
    uint32_t crit_start;
    uint32_t crit_end;

    if (app->ipc == NULL) {
        return;
    }
    sample_queue_watermarks(app);
    while (nd_amp_core0_recv(app->ipc, &message) == 1) {
        app->received++;
        app->ipc_rx_count++;
        crit_start = nd_cycle_counter_read();
        nd_rt_crit_enter(&app->crit, crit_start);
        nd_evt_latest_publish(&app->latest, (uint32_t)message.kind);
        crit_end = nd_cycle_counter_read();
        nd_rt_crit_exit(&app->crit, crit_end, APP_CORE_CPU_HZ,
                        APP_CORE_CRIT_BUDGET_US);
    }
    /* Drain the peer doorbell even when the message was already consumed. */
    (void)nd_rnc406_doorbell_take(ND_RNC406_CORE0);
}

static int send_heartbeat(struct nd_app_core *app)
{
    nd_ipc_msg_t message = {0};
    int rc;

    if (app->ipc == NULL) {
        return -1;
    }
    message.seq = app->sequence++;
    message.kind = APP_CORE_HEARTBEAT_KIND;
    message.value = (int32_t)app->received;
    rc = nd_amp_core0_send(app->ipc, &message);
    if (rc == 0) {
        app->ipc_tx_ok++;
    } else {
        app->ipc_tx_dropped++;
    }
    sample_queue_watermarks(app);
    return rc;
}

static int app_core_run_task(struct nd_app_core *app, int task)
{
    switch (task) {
    case APP_CORE_TASK_IPC_MAILBOX:
        poll_ipc(app);
        return 0;
    case APP_CORE_TASK_HEARTBEAT_TX:
        (void)send_heartbeat(app);
        return 0;
    default:
        return 0;
    }
}

int app_core_sched_run(nd_app_core_t *core, uint32_t now_us,
                       uint32_t slice_us)
{
    struct nd_app_core *state = (struct nd_app_core *)(void *)core;
    int ran = 0;
    uint32_t ran_mask = 0u;

    if (state == NULL || state->sched == NULL) {
        return -1;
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

int app_poll_once(void)
{
    int ran;
    uint32_t now_us;

    if (!s_app.ready) {
        return -1;
    }
    now_us = (s_app.tick > 0u ? s_app.tick - 1u : 0u) * APP_CORE_LOOP_PERIOD_US;
    ran = app_core_sched_run((nd_app_core_t *)&s_app, now_us,
                             APP_CORE_SLICE_US);
    if (ran < 0) {
        return ran;
    }
    if (nd_progress_wdog_ready_and_reset(&s_app.wdog, NULL) != 0) {
        nd_rnc406_wdt_kick();
    }
    return 0;
}

uint32_t app_received(void)
{
    return s_app.received;
}

int app_ready(void)
{
    return s_app.ready;
}

nd_app_core_t *app_core_instance(void)
{
    return (nd_app_core_t *)&s_app;
}

uint32_t app_core_active_mask(const nd_app_core_t *core)
{
    (void)core;
    return s_app.ready ? 1u : 0u;
}

int app_core_rings_empty(const nd_app_core_t *core)
{
    (void)core;
    return rings_empty(&s_app);
}

int app_core_latest_take(nd_app_core_t *core, uint32_t *value)
{
    struct nd_app_core *state = (struct nd_app_core *)(void *)core;

    if (state == NULL || value == NULL) {
        return 0;
    }
    return nd_evt_latest_consume(&state->latest, value);
}

int app_core_jitter(const nd_app_core_t *core, nd_jitter_hist_t *out)
{
    const struct nd_app_core *state =
        (const struct nd_app_core *)(const void *)core;

    if (state == NULL || out == NULL) {
        return -1;
    }
    *out = state->jitter;
    return 0;
}

int app_core_timing(const nd_app_core_t *core, nd_rt_cycle_stats_t *cycle,
                    nd_rt_crit_stats_t *crit)
{
    const struct nd_app_core *state =
        (const struct nd_app_core *)(const void *)core;

    if (state == NULL || cycle == NULL || crit == NULL) {
        return -1;
    }
    *cycle = state->cycle;
    *crit = state->crit;
    return 0;
}

int app_core_wdog_ready_and_reset(nd_app_core_t *core, uint32_t *stalled_mask)
{
    struct nd_app_core *state = (struct nd_app_core *)(void *)core;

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
size_t app_core_diag_dump(nd_app_core_t *core, char *out, size_t cap)
{
    struct nd_app_core *state = (struct nd_app_core *)(void *)core;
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

/* IPC component hook: this image is Core0, so a ring push rings Core1. */
void nd_port_ipc_doorbell_ring(void)
{
    nd_rnc406_doorbell(ND_RNC406_CORE1, 1u);
}
