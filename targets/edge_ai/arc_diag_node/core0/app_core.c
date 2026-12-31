#include "hfp_rtos_app.h"

#include <string.h>

#include "components/ai/runner/ai.h"
#include "components/core/rt_events/nd_rt_events.h"
#include "components/core/rt_sched/nd_rt_sched.h"
#include "components/core/rt_timing/nd_jitter_hist.h"
#include "components/core/rt_timing/nd_rt_timing.h"
#include "components/ipc/amp/dualcore.h"
#include "components/mod_abi/nd_mod_slot.h"
#include "domains/common/brownout_delta.h"
#include "domains/common/power_fsm.h"
#include "domains/common/rtc_event.h"
#include "domains/telemetry/ai/diagnostic.h"
#include "infra/drivers/npu/virtual_npu/virtual.h"
#include "infra/soc/nxp/mcxn947/mpu.h"
#include "targets/edge_ai/arc_diag_node/board/board.h"
#include "targets/edge_ai/arc_diag_node/core0/wiring_ai.h"
#include "module_slots.h"

#define AI_PERIOD_TICKS 1000u
#define MAX_EVENTS_PER_POLL 8u
#define MODEL_ROLLBACK_COUNTER 3u

#define APP_CORE_CPU_HZ 16000000u
#define APP_CORE_HARD_LOOP_US 10000u
#define APP_CORE_SLICE_US 2000u
#define APP_CORE_SCHED_GUARD_US 0u

enum {
    APP_CORE_TASK_NPU_EVENTS = 0,
    APP_CORE_TASK_AI_INFERENCE,
    APP_CORE_TASK_IPC_POWER
};

static const nd_rt_task_desc_t app_core_tasks[APP_CORE_TASK_COUNT] = {
    {
        .name = "NPU_EVENTS",
        .period_us = APP_CORE_HARD_LOOP_US,
        .deadline_us = 2u * APP_CORE_HARD_LOOP_US,
        .declared_max_us = 100u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
    {
        .name = "AI_INFERENCE",
        .period_us = APP_CORE_HARD_LOOP_US,
        .deadline_us = 2u * APP_CORE_HARD_LOOP_US,
        .declared_max_us = 300u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
    {
        .name = "IPC_POWER",
        .period_us = APP_CORE_HARD_LOOP_US,
        .deadline_us = 2u * APP_CORE_HARD_LOOP_US,
        .declared_max_us = 100u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
};

struct nd_app_core {
    nd_power_fsm_storage_t power_storage;
    nd_power_fsm_t *power;
    nd_rtc_events_storage_t events_storage;
    nd_rtc_events_t *events;
    nd_ai_runner_storage_t ai_storage;
    nd_ai_runner_t *ai;
    nd_npu_virtual_storage_t npu_storage;
    nd_npu_virtual_t *npu;
    nd_ai_diag_log_storage_t diag_storage;
    nd_ai_diag_log_t *diag;
    nd_brownout_delta_t delta;
    nd_amp_ipc_t *ipc;
    nd_rt_sched_storage_t sched_storage;
    nd_rt_sched_t *sched;
    nd_progress_wdog_t wdog;
    nd_evt_latest_t latest;
    nd_jitter_hist_t jitter;
    nd_rt_cycle_stats_t cycles;
    nd_mod_slot_table_t modules;
    nd_ai_npu_port_t npu_port;
    nd_ai_power_port_t power_port;
    uint32_t tick;
    uint32_t last_inference;
    uint32_t trips;
    uint8_t input[64];
};

/* The composition root owns the one instance; no shared mutable domain object
 * and no pointer is placed in the shared SRAM blob. */
static struct nd_app_core core;

static void npu_irq_post(void *ctx)
{
    struct nd_app_core *app = (struct nd_app_core *)ctx;

    if (app->events != NULL) {
        (void)nd_rtc_post(app->events, EVT_NPU_DONE, 0u);
    }
}

static int npu_submit(void *ctx, const uint8_t *weights,
                      uint32_t weights_bytes, uint32_t input_offset,
                      uint32_t input_bytes, uint32_t output_offset,
                      uint32_t output_bytes)
{
    struct nd_app_core *app = (struct nd_app_core *)ctx;

    return nd_npu_virtual_submit(app->npu, weights, weights_bytes,
                                 input_offset, input_bytes, output_offset,
                                 output_bytes);
}

static int npu_power_gate(void *ctx, int on)
{
    struct nd_app_core *app = (struct nd_app_core *)ctx;

    nd_npu_virtual_power_gate(app->npu, on);
    return 0;
}

static int power_hold(void *ctx)
{
    struct nd_app_core *app = (struct nd_app_core *)ctx;

    return nd_power_fsm_hold(app->power, ND_ACTIVE_NPU);
}

static int power_release(void *ctx)
{
    struct nd_app_core *app = (struct nd_app_core *)ctx;

    return nd_power_fsm_release(app->power, ND_ACTIVE_NPU);
}

static void ai_emit(void *ctx, const nd_ai_diag_result_t *result)
{
    struct nd_app_core *app = (struct nd_app_core *)ctx;

    if (app->diag != NULL) {
        (void)nd_ai_diag_log_append(app->diag, result, app->tick);
    }
}

static void start_inference(void)
{
    if ((core.ai == NULL) || (nd_ai_loaded(core.ai) == 0)
        || (nd_ai_state(core.ai) != AI_IDLE)) {
        return;
    }
    if ((core.tick - core.last_inference) < AI_PERIOD_TICKS) {
        return;
    }
    core.last_inference = core.tick;
    (void)nd_ai_run(core.ai, core.input, sizeof(core.input),
                    board_monotonic_ticks());
}

static void handle_ipc(void)
{
    nd_ipc_msg_t message;
    uint32_t count = 0u;

    if (core.ipc == NULL) {
        return;
    }
    while ((count < MAX_EVENTS_PER_POLL)
           && (nd_amp_core0_recv(core.ipc, &message) == 1)) {
        if (message.kind == BOARD_IPC_TRIP) {
            core.trips++;
        }
        count++;
    }
}

static void brownout_step(void)
{
    nd_power_event_t event;
    nd_power_effects_t effects;

    if (board_lvd_active()) {
        if (nd_power_fsm_state(core.power) != ND_POWER_BROWNOUT_SAVING) {
            /* Preemption order: the NPU rail goes down before the delta
             * record is sealed. The host test pins this order. */
            nd_ai_brownout(core.ai);
            event = (nd_power_event_t){ ND_POWER_EVENT_BROWNOUT, 0u };
            effects = nd_power_fsm_dispatch(core.power, &event, 0);
            if ((effects & ND_POWER_EFFECT_COMMIT_DELTA) != 0u) {
                nd_brownout_delta_init(&core.delta);
                nd_brownout_delta_seal(&core.delta);
                event = (nd_power_event_t){
                    ND_POWER_EVENT_DELTA_COMMITTED, 0u };
                (void)nd_power_fsm_dispatch(core.power, &event, 0);
            }
            if (core.ipc != NULL) {
                (void)nd_amp_core0_request_gate(core.ipc);
            }
        }
        /* Core 1 may park after the first pass, so retry the gate here. */
        if (core.ipc != NULL && nd_amp_core0_can_gate(core.ipc) != 0) {
            (void)board_core1_power(0);
        }
    } else if (nd_power_fsm_state(core.power) == ND_POWER_BROWNOUT_SAVING) {
        event = (nd_power_event_t){ ND_POWER_EVENT_LVD_CLEARED, 0u };
        (void)nd_power_fsm_dispatch(core.power, &event, 0);
        if (core.ipc != NULL) {
            (void)nd_amp_core0_release_gate(core.ipc);
        }
        (void)board_core1_power(1);
    }
}

static void power_step(void)
{
    nd_power_event_t event = { ND_POWER_EVENT_SLEEP_REQUEST, 0u };
    nd_power_effects_t effects;

    if ((core.ipc == NULL) || (nd_power_fsm_mask(core.power) != 0u)
        || nd_power_fsm_state(core.power) == ND_POWER_BROWNOUT_SAVING) {
        return; /* the brownout path owns the gate while saving */
    }
    (void)nd_amp_core0_request_gate(core.ipc);
    if (nd_amp_core0_can_gate(core.ipc) == 0) {
        return;
    }
    effects = nd_power_fsm_dispatch(core.power, &event, 1);
    if ((effects & ND_POWER_EFFECT_ENTER_DEEP_SLEEP) != 0u) {
        nd_npu_virtual_power_gate(core.npu, 0);
        (void)board_core1_power(0);
    } else {
        (void)nd_amp_core0_release_gate(core.ipc);
    }
}

static void drain_events(void)
{
    nd_rtc_event_t event;
    uint32_t count = 0u;

    while ((count < MAX_EVENTS_PER_POLL)
           && (nd_rtc_fetch(core.events, &event) == 1)) {
        nd_evt_latest_publish(&core.latest, (uint32_t)event.type);
        switch (event.type) {
        case EVT_NPU_DONE:
            /* The NPU irq posts the event; the runner still needs the done
             * latch before the step can leave AI_WAIT_NPU_IRQ. */
            nd_ai_npu_done(core.ai);
            (void)nd_ai_step(core.ai, board_monotonic_ticks());
            break;
        case EVT_BROWNOUT:
            brownout_step();
            break;
        case EVT_LPTIM_TICK:
            start_inference();
            break;
        default:
            break;
        }
        count++;
    }
}

static uint32_t app_now_us(void)
{
    uint64_t ticks = board_monotonic_ticks();

    return (uint32_t)((ticks * 1000000u) / (uint64_t)BOARD_TICK_HZ);
}

uint32_t app_core_now_us(const nd_app_core_t *app)
{
    (void)app;
    return app_now_us();
}

static int app_core_run_task(nd_app_core_t *app, int task,
                             uint32_t now_us, int urgent_brownout)
{
    switch (task) {
    case APP_CORE_TASK_NPU_EVENTS:
        (void)now_us;
        drain_events();
        return 0;
    case APP_CORE_TASK_AI_INFERENCE:
        (void)now_us;
        if (app->ai != NULL) {
            (void)nd_ai_step(app->ai, board_monotonic_ticks());
        }
        start_inference();
        return 0;
    case APP_CORE_TASK_IPC_POWER:
        (void)now_us;
        handle_ipc();
        if (urgent_brownout == 0) {
            brownout_step();
        }
        power_step();
        return 0;
    default:
        return -1;
    }
}

int app_core_sched_run(nd_app_core_t *app, uint32_t now_us,
                       uint32_t slice_us)
{
    uint32_t remaining = slice_us;
    uint32_t ran_mask = 0u;
    int ran = 0;
    int urgent_brownout;
    int urgent_events;

    if (app == NULL || app->sched == NULL) {
        return -1;
    }
    urgent_brownout = board_lvd_active()
                      || nd_power_fsm_state(app->power)
                             == ND_POWER_BROWNOUT_SAVING;
    uint32_t urgent_events_elapsed = 0u;
    if (urgent_brownout != 0) {
        uint32_t urgent_start = app_now_us();
        uint32_t urgent_elapsed;
        /* Brownout preempts the cadence; brownout_step keeps the NPU
         * power-off before delta-seal commit ordering. Publish EVT_BROWNOUT
         * only while LVD is active so an LVD-clear exit does not overwrite
         * the latest event back to BROWNOUT. */
        brownout_step();
        if (board_lvd_active()) {
            nd_evt_latest_publish(&app->latest, (uint32_t)EVT_BROWNOUT);
        }
        urgent_elapsed = app_now_us() - urgent_start;
        remaining = urgent_elapsed >= remaining ? 0u : (remaining - urgent_elapsed);
        nd_progress_wdog_heartbeat(
            &app->wdog, APP_CORE_TASK_BIT(APP_CORE_TASK_IPC_POWER));
    }
    urgent_events = (app->events != NULL)
                    && (nd_rtc_events_pending(app->events) != 0u);
    if (urgent_events != 0) {
        uint32_t urgent_start = app_now_us();
        drain_events();
        urgent_events_elapsed = app_now_us() - urgent_start;
        remaining = urgent_events_elapsed >= remaining ? 0u : (remaining - urgent_events_elapsed);
        nd_progress_wdog_heartbeat(
            &app->wdog, APP_CORE_TASK_BIT(APP_CORE_TASK_NPU_EVENTS));
    }
    while ((uint32_t)ran < APP_CORE_TASK_COUNT) {
        int task = nd_rt_sched_next(app->sched, now_us, remaining);
        uint32_t bit;
        uint32_t start_us;
        uint32_t elapsed;
        const nd_rt_task_desc_t *desc;

        if (task == ND_RT_SCHED_NONE) {
            break;
        }
        bit = APP_CORE_TASK_BIT(task);
        if ((ran_mask & bit) != 0u) {
            nd_rt_sched_finish(app->sched, task, now_us, 0u);
            break;
        }
        desc = nd_rt_sched_task_desc(app->sched, (uint32_t)task);
        if (desc == NULL) {
            break;
        }
        start_us = app_now_us();
        if (task == APP_CORE_TASK_NPU_EVENTS && urgent_events != 0) {
            /* Already drained at the top of the loop; report measured drain time. */
            elapsed = urgent_events_elapsed;
        } else {
            (void)app_core_run_task(app, task, now_us, urgent_brownout);
            elapsed = app_now_us() - start_us;
        }
        nd_rt_sched_finish(app->sched, task, now_us + elapsed, elapsed);
        nd_progress_wdog_heartbeat(&app->wdog, bit);
        ran_mask |= bit;
        ran++;
        {
            uint32_t charge = elapsed > desc->declared_max_us
                                  ? elapsed
                                  : desc->declared_max_us;
            if (charge <= remaining) {
                remaining -= charge;
            } else {
                remaining = 0u;
            }
        }
    }
    return ran;
}

int app_core_wdog_ready_and_reset(nd_app_core_t *app, uint32_t *stalled_mask)
{
    if (app == NULL) {
        if (stalled_mask != NULL) {
            *stalled_mask = 0u;
        }
        return 0;
    }
    return nd_progress_wdog_ready_and_reset(&app->wdog, stalled_mask);
}

nd_rt_sched_t *app_core_sched(nd_app_core_t *app)
{
    return app != NULL ? app->sched : NULL;
}

const nd_jitter_hist_t *app_core_jitter(const nd_app_core_t *app)
{
    return app != NULL ? &app->jitter : NULL;
}

const nd_rt_cycle_stats_t *app_core_cycles(const nd_app_core_t *app)
{
    return app != NULL ? &app->cycles : NULL;
}

nd_evt_latest_t *app_core_latest(nd_app_core_t *app)
{
    return app != NULL ? &app->latest : NULL;
}

nd_power_fsm_t *app_core_power(nd_app_core_t *app)
{
    return app != NULL ? app->power : NULL;
}

int app_core_post_event(nd_app_core_t *app, int type, uint32_t data)
{
    if (app == NULL || app->events == NULL) {
        return -1;
    }
    return nd_rtc_post(app->events, (nd_rtc_event_type_t)type, data);
}

int app_core_npu_powered(const nd_app_core_t *app)
{
    return app != NULL ? nd_npu_virtual_powered(app->npu) : 0;
}

int app_core_ai_state(const nd_app_core_t *app)
{
    return app != NULL ? (int)nd_ai_state(app->ai) : 0;
}

const nd_brownout_delta_t *app_core_delta(const nd_app_core_t *app)
{
    return app != NULL ? &app->delta : NULL;
}

__attribute__((used, retain))
size_t app_core_diag_dump(nd_app_core_t *app, char *out, size_t cap)
{
    nd_rt_queue_diag_t queues[2];
    size_t count = 0u;

    if (app == NULL) {
        return 0u;
    }
    memset(queues, 0, sizeof(queues));
    if (app->ipc != NULL) {
        uint32_t current = nd_amp_core1_to_core0_count(app->ipc);
        uint32_t pending = nd_amp_core0_to_core1_count(app->ipc);

        queues[count].depth = ND_AMP_IPC_RING_CAPACITY;
        queues[count].current = current;
        queues[count].high_watermark = current > pending ? current : pending;
        queues[count].rx = app->trips;
        count++;
    }
    if (app->events != NULL) {
        queues[count].depth = ND_RTC_P0_CAPACITY;
        queues[count].current = nd_rtc_events_pending(app->events);
        queues[count].high_watermark = queues[count].current;
        queues[count].rx = queues[count].current;
        count++;
    }
    return nd_rt_diag_dump(out, cap, queues, count, app->sched);
}

void app_init(void)
{
    nd_npu_virtual_config_t npu_config;
    nd_ai_config_t ai_config;
    nd_model_blob_t model;
    uint32_t index;

    memset(&core, 0, sizeof(core));
    board_init();
    core.power = nd_power_fsm_init(&core.power_storage);
    (void)nd_mod_slot_table_init(&core.modules, nd_edge_ai_module_slots(),
                                 nd_edge_ai_module_slot_count());
    core.events = nd_rtc_events_init(&core.events_storage, ND_RTC_P0_CAPACITY,
                                     ND_RTC_P1_CAPACITY,
                                     ND_RTC_P2_CAPACITY);
    core.diag = (nd_ai_diag_log_t *)(void *)&core.diag_storage;
    nd_ai_diag_log_init(core.diag);
    for (index = 0u; index < sizeof(core.input); index++) {
        core.input[index] = (uint8_t)(index * 3u);
    }

    npu_config.arena = s_npu_tensor_arena;
    npu_config.arena_bytes = (uint32_t)sizeof(s_npu_tensor_arena);
    npu_config.done = npu_irq_post;
    npu_config.done_ctx = &core;
    core.npu = nd_npu_virtual_init(&core.npu_storage, &npu_config);
    nd_npu_virtual_power_gate(core.npu, 0);

    wiring_ai_model(&model);
    memset(&ai_config, 0, sizeof(ai_config));
    ai_config.model = model;
    ai_config.expected_schema_sha256 = wiring_ai_expected_schema();
    ai_config.rollback_counter = MODEL_ROLLBACK_COUNTER;
    ai_config.verify = wiring_ai_verify_port();
    ai_config.arena = s_npu_tensor_arena;
    ai_config.arena_bytes = sizeof(s_npu_tensor_arena);
    core.npu_port = (nd_ai_npu_port_t){
        .ctx = &core,
        .submit = npu_submit,
        .power_gate = npu_power_gate,
    };
    core.power_port = (nd_ai_power_port_t){
        .ctx = &core,
        .hold = power_hold,
        .release = power_release,
    };
    ai_config.npu = &core.npu_port;
    ai_config.power = &core.power_port;
    ai_config.emit = ai_emit;
    ai_config.emit_ctx = &core;
    ai_config.timeout_ms = 20u;
    core.ai = nd_ai_init(&core.ai_storage, &ai_config);
    if (core.ai != NULL) {
        (void)nd_ai_load_model(core.ai);
    }

    core.ipc = nd_amp_ipc_init(&board_shared_ipc);
    if (core.ipc != NULL) {
        nd_ipc_msg_t message;

        (void)nd_amp_release_core1(core.ipc);
        memset(&message, 0, sizeof(message));
        message.kind = BOARD_IPC_POLICY;
        message.value = (int32_t)BOARD_DEFAULT_TRIP_MA;
        (void)nd_amp_core0_send(core.ipc, &message);
    }
    nd_cycle_counter_init();
    core.sched = nd_rt_sched_init(&core.sched_storage, app_core_tasks,
                                  APP_CORE_TASK_COUNT,
                                  APP_CORE_SCHED_GUARD_US);
    nd_progress_wdog_init(&core.wdog, APP_CORE_TASK_REQUIRED_MASK);
    nd_evt_latest_init(&core.latest);
    nd_jitter_hist_init(&core.jitter);
    nd_rt_cycle_stats_init(&core.cycles);
}

void app_tick(void)
{
    core.tick++;
}

int app_poll_once(nd_app_core_t *app)
{
    uint32_t start_cycles;
    uint32_t end_cycles;
    uint32_t elapsed_us;
    uint32_t stalled = 0u;
    int ran;

    if (app == NULL) {
        return 0;
    }
    start_cycles = nd_cycle_counter_read();
    if (core.npu != NULL) {
        (void)nd_npu_virtual_step(core.npu);
    }
    ran = app_core_sched_run(app, app_now_us(), APP_CORE_SLICE_US);
    end_cycles = nd_cycle_counter_read();
    nd_rt_cycle_record(&app->cycles, start_cycles, end_cycles,
                       APP_CORE_CPU_HZ, APP_CORE_HARD_LOOP_US);
    elapsed_us = nd_rt_cycles_to_us(end_cycles - start_cycles,
                                    APP_CORE_CPU_HZ);
    nd_jitter_hist_record(&app->jitter, elapsed_us, APP_CORE_HARD_LOOP_US);
    (void)app_core_wdog_ready_and_reset(app, &stalled);
    return ran >= 0 ? 1 : 0;
}

/* ARMv8-M MemManage: isolate every module that was active, drop all module
 * regions, rewrite the stacked PC to the safe park loop and keep the
 * resident core from re-entering the faulting instruction. The weak vector
 * alias in infra/soc/nxp/mcxn947/startup.c resolves to this definition. */
void MemManage_Handler(void);
void nd_mem_manage_fault(uint32_t *frame);

static void mem_manage_park(void)
{
    for (;;) {
#if defined(__arm__)
        __asm volatile("wfi");
#endif
    }
}

void nd_mem_manage_fault(uint32_t *frame)
{
    volatile uint32_t *cfsr = (volatile uint32_t *)(uintptr_t)0xE000ED28u;
    uint32_t mmfsr;
    uint32_t slot;

    /* Read the fault status before clearing it: MSTKERR means the hardware
     * could not stack a frame, so the PSP frame pointer is unusable. */
    mmfsr = *cfsr & 0xFFu;
    for (slot = 0u; slot < nd_edge_ai_module_slot_count(); slot++) {
        if (nd_mod_slot_is_active(&core.modules, slot)) {
            (void)nd_mod_slot_isolate(&core.modules, slot);
        }
    }
    nd_mpu_disable_slots(nd_edge_ai_module_mpu_region_count());
    *cfsr = 0x000000FFu; /* write one to clear the MMFSR bits */
#if defined(__arm__)
    /* PRIVDEFENA only covers privileged accesses: return to Thread mode as
     * privileged, or the park instruction fetch faults again immediately. */
    {
        uint32_t control;

        __asm volatile("mrs %0, control" : "=r"(control));
        control &= ~1u;
        __asm volatile("msr control, %0" : : "r"(control) : "memory");
        __asm volatile("isb");
    }
#endif
    /* A stack-overflow fault or an unusable frame must not be returned to:
     * park in the handler instead of escalating to HardFault. */
    if (((mmfsr & 0x10u) != 0u)
        || (nd_mod_fault_rewrite_pc(frame,
                                    (uint32_t)(uintptr_t)mem_manage_park)
            != 0)) {
#if defined(__arm__)
        mem_manage_park();
#endif
        return;
    }
}

/* The hardware enters with EXC_RETURN in LR and the stacked frame on MSP or
 * PSP; pass its address to the C handler, which returns through LR. */
#if defined(__arm__)
__attribute__((naked)) void MemManage_Handler(void)
{
    __asm volatile("tst lr, #4\n\t"
                   "ite eq\n\t"
                   "mrseq r0, msp\n\t"
                   "mrsne r0, psp\n\t"
                   "b nd_mem_manage_fault\n\t");
}
#else
/* Host builds (unit tests, audit repros) have no exception frame. */
void MemManage_Handler(void)
{
    nd_mem_manage_fault(NULL);
}
#endif

uint32_t app_core_active_mask(const nd_app_core_t *app)
{
    (void)app;
    return nd_power_fsm_mask(core.power);
}

int app_core_rings_empty(const nd_app_core_t *app)
{
    (void)app;
    if (core.events == NULL) {
        return 1;
    }
    if (nd_rtc_events_empty(core.events) == 0) {
        return 0;
    }
    if (core.ipc == NULL) {
        return 1;
    }
    return (nd_amp_core0_to_core1_count(core.ipc) == 0u)
           && (nd_amp_core1_to_core0_count(core.ipc) == 0u);
}

nd_app_core_t *app_core_instance(void)
{
    return &core;
}
