#include "hfp_rtos_app.h"

#include <string.h>

#include "components/core/rt_events/nd_rt_events.h"
#include "components/core/rt_sched/nd_rt_sched.h"
#include "components/core/rt_timing/nd_jitter_hist.h"
#include "components/core/rt_timing/nd_rt_timing.h"
#include "components/ipc/amp/dualcore.h"
#include "components/protocol/modbus/include/nd_modbus.h"
#include "components/services/mbus/mbus_client.h"
#include "domains/common/power_fsm.h"
#include "targets/energy_control/bms_pcs_dualcore/board/board.h"

#define POLICY_DEFAULT_TRIP_MA 2000u
#define GATE_WAKE_TICKS 100u
#define MAX_RX_PER_POLL 8u
#define BMS_REGISTER_WORDS 20u
#define MODBUS_MAX_FRAME 256u
#define MODBUS_RESPONSE_BYTES 256u

#define APP_CORE_CPU_HZ 16000000u
#define APP_CORE_HARD_LOOP_US 10000u
#define APP_CORE_SLICE_US 2000u
#define APP_CORE_SCHED_GUARD_US 0u

enum {
    APP_CORE_TASK_IPC_MAILBOX = 0,
    APP_CORE_TASK_MODBUS_POLL,
    APP_CORE_TASK_POWER_BROWNOUT
};

static const nd_rt_task_desc_t app_core_tasks[APP_CORE_TASK_COUNT] = {
    {
        .name = "IPC_MAILBOX",
        .period_us = APP_CORE_HARD_LOOP_US,
        .deadline_us = 2u * APP_CORE_HARD_LOOP_US,
        .declared_max_us = 100u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
    {
        .name = "MODBUS_POLL",
        .period_us = APP_CORE_HARD_LOOP_US,
        .deadline_us = 2u * APP_CORE_HARD_LOOP_US,
        .declared_max_us = 300u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
    {
        .name = "POWER_BROWNOUT",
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
    nd_mbus_state_storage_t mbus_storage;
    nd_mbus_state_t *mbus;
    nd_modbus_t modbus;
    uint16_t registers[BMS_REGISTER_WORDS];
    nd_amp_ipc_t *ipc;
    nd_rt_sched_storage_t sched_storage;
    nd_rt_sched_t *sched;
    nd_progress_wdog_t wdog;
    nd_evt_latest_t latest;
    nd_jitter_hist_t jitter;
    nd_rt_cycle_stats_t cycles;
    uint32_t tick;
    uint32_t gated_tick;
    uint32_t received;
    uint32_t trips;
    uint32_t threshold_ma;
    uint8_t uart_frame[MODBUS_MAX_FRAME];
    uint32_t uart_fill;
    uint8_t gated;
};

/* The composition root owns the one instance; no shared mutable domain object
 * and no pointer is placed in the shared SRAM blob. */
static struct nd_app_core core;

static void send_kind(uint16_t kind, int32_t value);

/* Schema handles to the register file: measurements 1001..1007,
 * input status 2001..2003, single-write setpoints 3001..3003 and block
 * setpoints 4001..4003 (4001 spans two words). */
static uint32_t field_index(uint32_t field_id, uint16_t offset)
{
    uint32_t base;

    if (field_id >= 1001u && field_id <= 1007u) {
        base = field_id - 1001u;
    } else if (field_id >= 2001u && field_id <= 2003u) {
        base = 7u + (field_id - 2001u);
    } else if (field_id == 3001u) {
        base = 10u; /* 32-bit trip threshold spans two registers */
    } else if (field_id == 3002u) {
        base = 12u;
    } else if (field_id == 3003u) {
        base = 13u;
    } else if (field_id == 4001u) {
        base = 14u;
    } else if (field_id == 4002u) {
        base = 16u;
    } else if (field_id == 4003u) {
        base = 17u;
    } else {
        return BMS_REGISTER_WORDS;
    }
    base += (uint32_t)offset;
    return base < BMS_REGISTER_WORDS ? base : BMS_REGISTER_WORDS;
}

static int modbus_field_read(void *ctx, uint32_t field_id, uint16_t offset,
                             uint16_t *value)
{
    struct nd_app_core *app = ctx;
    uint32_t index = field_index(field_id, offset);

    if (app == NULL || value == NULL || index >= BMS_REGISTER_WORDS) {
        return -1;
    }
    *value = app->registers[index];
    return 0;
}

static int modbus_field_write(void *ctx, uint32_t field_id, uint16_t offset,
                              uint16_t value)
{
    struct nd_app_core *app = ctx;
    uint32_t index = field_index(field_id, offset);

    if (app == NULL || index >= BMS_REGISTER_WORDS) {
        return -1;
    }
    if (field_id == 3001u) {
        uint16_t low = offset == 0u ? value : app->registers[10];
        uint16_t high = offset == 1u ? value : app->registers[11];
        uint32_t threshold = (uint32_t)low | ((uint32_t)high << 16);
        if (threshold == 0u || threshold > BOARD_SAMPLE_MAX_MA) {
            return -1;
        }
        app->registers[10] = low;
        app->registers[11] = high;
        app->threshold_ma = threshold;
        send_kind(BOARD_IPC_POLICY, (int32_t)threshold);
        return 0;
    }
    app->registers[index] = value;
    return 0;
}

static int mbus_read(void *context, uint8_t channel,
                     nd_mbus_readout_t *readout)
{
    (void)context;
    (void)channel;
    (void)readout;
    return -1;
}

static int mbus_write(void *context, uint8_t channel, const uint8_t *data,
                      size_t length)
{
    (void)context;
    (void)channel;
    (void)data;
    (void)length;
    return -1;
}

static int mbus_command(void *context, uint8_t channel,
                        nd_mbus_command_t command, uint8_t argument)
{
    (void)context;
    (void)channel;
    (void)command;
    (void)argument;
    return -1;
}

static const nd_mbus_port_t mbus_port = {
    .ctx = NULL,
    .read = mbus_read,
    .write = mbus_write,
    .command = mbus_command,
};

static void send_kind(uint16_t kind, int32_t value)
{
    nd_ipc_msg_t message;

    if (core.ipc == NULL) {
        return;
    }
    memset(&message, 0, sizeof(message));
    message.kind = kind;
    message.value = value;
    message.stamp = core.tick;
    (void)nd_amp_core0_send(core.ipc, &message);
}

static void handle_message(const nd_ipc_msg_t *message)
{
    switch (message->kind) {
    case BOARD_IPC_TRIP:
        core.trips++;
        (void)nd_power_fsm_hold(core.power, ND_ACTIVE_IPC);
        nd_evt_latest_publish(&core.latest, message->kind);
        break;
    case BOARD_IPC_TELEMETRY:
        if ((uint32_t)message->value <= core.threshold_ma) {
            (void)nd_power_fsm_release(core.power, ND_ACTIVE_IPC);
        }
        nd_evt_latest_publish(&core.latest, message->kind);
        break;
    default:
        break;
    }
}

static void poll_mailbox(void)
{
    nd_ipc_msg_t message;
    uint32_t count = 0u;

    while (count < MAX_RX_PER_POLL
           && nd_amp_core0_recv(core.ipc, &message) == 1) {
        core.received++;
        handle_message(&message);
        count++;
    }
}

/* Modbus RTU frame length: fixed for 0x03/0x04/0x06 and byte-count driven
 * for 0x10. Returns 0 until the function byte and byte count are present. */
static size_t modbus_frame_length(const uint8_t *frame, uint32_t fill)
{
    if (fill < 7u) {
        return 0u;
    }
    if (frame[1] == 0x10u) {
        return 9u + (size_t)frame[6];
    }
    return 8u;
}

static void poll_modbus(void)
{
    uint8_t bytes[16];
    int count = board_comm_recv(bytes, sizeof(bytes));
    int index;

    for (index = 0; index < count; index++) {
        size_t expected;

        if (core.uart_fill >= MODBUS_MAX_FRAME) {
            core.uart_fill = 0u;
        }
        core.uart_frame[core.uart_fill] = bytes[index];
        core.uart_fill++;
        expected = modbus_frame_length(core.uart_frame, core.uart_fill);
        if (expected == 0u || core.uart_fill < expected) {
            continue;
        }
        {
            uint8_t response[MODBUS_RESPONSE_BYTES];
            size_t response_length;

            response_length = nd_modbus_handle(&core.modbus,
                                               core.uart_frame, expected,
                                               response, sizeof(response));
            core.uart_fill = 0u;
            if (response_length != 0u) {
                (void)board_comm_send(response,
                                      (uint32_t)response_length);
            }
        }
    }
}

static void power_step(void)
{
    nd_power_event_t event = { ND_POWER_EVENT_SLEEP_REQUEST, 0u };
    nd_power_effects_t effects;

    if (core.ipc == NULL || core.gated != 0u
        || nd_power_fsm_state(core.power) == ND_POWER_BROWNOUT_SAVING) {
        return; /* the brownout path owns the gate while saving */
    }
    /* Ask Core 1 to park, then wait for idle + empty rings before gating. */
    (void)nd_amp_core0_request_gate(core.ipc);
    if (nd_amp_core0_can_gate(core.ipc) == 0) {
        return;
    }
    effects = nd_power_fsm_dispatch(core.power, &event, 1);
    if ((effects & ND_POWER_EFFECT_ENTER_DEEP_SLEEP) != 0u) {
        (void)board_core1_power(0);
        core.gated = 1u;
        core.gated_tick = core.tick;
    } else {
        /* The power FSM refused sleep; let Core 1 resume sampling. */
        (void)nd_amp_core0_release_gate(core.ipc);
    }
}

static void brownout_step(void)
{
    nd_power_event_t event;
    nd_power_effects_t effects;

    if (core.ipc == NULL) {
        return;
    }
    if (board_lvd_active()) {
        if (nd_power_fsm_state(core.power) != ND_POWER_BROWNOUT_SAVING) {
            nd_evt_latest_publish(&core.latest,
                                  (uint32_t)ND_POWER_EVENT_BROWNOUT);
            (void)nd_amp_core0_request_gate(core.ipc);
            event = (nd_power_event_t){ ND_POWER_EVENT_BROWNOUT, 0u };
            effects = nd_power_fsm_dispatch(core.power, &event, 0);
            if ((effects & ND_POWER_EFFECT_COMMIT_DELTA) != 0u) {
                /* This node keeps no persistent energy delta; acknowledge the
                 * commit so the FSM drains when LVD clears. */
                event = (nd_power_event_t){
                    ND_POWER_EVENT_DELTA_COMMITTED, 0u };
                (void)nd_power_fsm_dispatch(core.power, &event, 0);
            }
        }
        /* Same idle handshake as DEEP_SLEEP: Core 1 may park after the first
         * pass, so retry the gate on every brownout poll. */
        if (core.gated == 0u && nd_amp_core0_can_gate(core.ipc) != 0) {
            (void)board_core1_power(0);
            core.gated = 1u;
            core.gated_tick = core.tick;
        }
    } else if (nd_power_fsm_state(core.power) == ND_POWER_BROWNOUT_SAVING) {
        nd_evt_latest_publish(&core.latest,
                              (uint32_t)ND_POWER_EVENT_LVD_CLEARED);
        event = (nd_power_event_t){ ND_POWER_EVENT_LVD_CLEARED, 0u };
        (void)nd_amp_core0_release_gate(core.ipc);
        (void)nd_power_fsm_dispatch(core.power, &event, 0);
        (void)board_core1_power(1);
        core.gated = 0u;
    }
}

static void wake_step(void)
{
    nd_power_event_t event = { ND_POWER_EVENT_WAKEUP, ND_WAKE_IPC };

    (void)nd_amp_core0_release_gate(core.ipc);
    (void)board_core1_power(1);
    (void)nd_power_fsm_dispatch(core.power, &event, 0);
    core.gated = 0u;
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
    case APP_CORE_TASK_IPC_MAILBOX:
        poll_mailbox();
        return 0;
    case APP_CORE_TASK_MODBUS_POLL:
        poll_modbus();
        return 0;
    case APP_CORE_TASK_POWER_BROWNOUT:
        (void)now_us;
        power_step();
        if (urgent_brownout == 0) {
            brownout_step();
        }
        return 0;
    default:
        (void)app;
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

    if (app == NULL || app->sched == NULL) {
        return -1;
    }
    urgent_brownout = board_lvd_active()
                      || nd_power_fsm_state(app->power)
                             == ND_POWER_BROWNOUT_SAVING;
    if (urgent_brownout != 0) {
        uint32_t urgent_start = app_now_us();
        uint32_t urgent_elapsed;
        /* Brownout must preempt the cadence, never wait for a periodic poll.
         * brownout_step() owns latest-event publication so an LVD clear is
         * reported as LVD_CLEARED, not overwritten back to BROWNOUT. */
        brownout_step();
        urgent_elapsed = app_now_us() - urgent_start;
        remaining = urgent_elapsed >= remaining ? 0u : (remaining - urgent_elapsed);
        nd_progress_wdog_heartbeat(
            &app->wdog, APP_CORE_TASK_BIT(APP_CORE_TASK_POWER_BROWNOUT));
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
        (void)app_core_run_task(app, task, now_us, urgent_brownout);
        elapsed = app_now_us() - start_us;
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

__attribute__((used, retain))
size_t app_core_diag_dump(nd_app_core_t *app, char *out, size_t cap)
{
    nd_rt_queue_diag_t queue;
    size_t count = 0u;

    if (app == NULL) {
        return 0u;
    }
    memset(&queue, 0, sizeof(queue));
    if (app->ipc != NULL) {
        uint32_t current = nd_amp_core1_to_core0_count(app->ipc);
        uint32_t pending = nd_amp_core0_to_core1_count(app->ipc);

        queue.depth = ND_AMP_IPC_RING_CAPACITY;
        queue.current = current;
        queue.high_watermark = current > pending ? current : pending;
        queue.rx = app->received;
        queue.dropped = 0u;
        count = 1u;
    }
    return nd_rt_diag_dump(out, cap, &queue, count, app->sched);
}

void app_init(void)
{
    nd_modbus_field_port_t port;

    memset(&core, 0, sizeof(core));
    board_init();
    core.power = nd_power_fsm_init(&core.power_storage);
    core.mbus = nd_mbus_init(&core.mbus_storage);
    nd_mbus_bind_port(core.mbus, &mbus_port);
    port.read = modbus_field_read;
    port.write = modbus_field_write;
    port.ctx = &core;
    nd_modbus_init(&core.modbus, 1u, port);
    core.threshold_ma = POLICY_DEFAULT_TRIP_MA;
    core.registers[10] = (uint16_t)(POLICY_DEFAULT_TRIP_MA & 0xFFFFu);
    core.registers[11] = (uint16_t)(POLICY_DEFAULT_TRIP_MA >> 16);
    core.ipc = nd_amp_ipc_init(&board_shared_ipc);
    if (core.ipc != NULL) {
        (void)nd_amp_release_core1(core.ipc);
        send_kind(BOARD_IPC_POLICY, (int32_t)core.threshold_ma);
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
    if (core.gated != 0u && core.tick - core.gated_tick >= GATE_WAKE_TICKS
        && nd_power_fsm_state(core.power) == ND_POWER_DEEP_SLEEP) {
        wake_step();
    }
}

int app_poll_once(nd_app_core_t *app)
{
    uint32_t start_cycles;
    uint32_t end_cycles;
    uint32_t elapsed_us;
    uint32_t stalled = 0u;
    int ran;

    if (app == NULL || app->ipc == NULL) {
        return 0;
    }
    start_cycles = nd_cycle_counter_read();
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

uint32_t app_core_active_mask(const nd_app_core_t *app)
{
    return app == NULL ? 0u : nd_power_fsm_mask(app->power);
}

int app_core_rings_empty(const nd_app_core_t *app)
{
    if (app == NULL || app->ipc == NULL) {
        return 1;
    }
    return nd_amp_core0_to_core1_count(app->ipc) == 0u
           && nd_amp_core1_to_core0_count(app->ipc) == 0u;
}

nd_app_core_t *app_core_instance(void)
{
    return &core;
}
