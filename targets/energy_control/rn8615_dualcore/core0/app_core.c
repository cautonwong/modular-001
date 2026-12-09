#include "hfp_rtos_app.h"

#include <string.h>

#include "components/ipc/amp/dualcore.h"
#include "domains/common/power_fsm.h"
#include "targets/energy_control/rn8615_dualcore/board/board.h"

#define TELEMETRY_TICK 100u
#define CONSOLE_LINE_MAX 32u

struct nd_app_core {
    nd_power_fsm_storage_t power_storage;
    nd_power_fsm_t *power;
    nd_amp_ipc_t *ipc;
    uint32_t tick;
    uint32_t seq;
    uint32_t threshold_ma;
    uint32_t telemetry;
    uint32_t trips;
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

static void send_kind(uint16_t kind, int32_t value)
{
    nd_ipc_msg_t message;

    if (core.ipc == NULL) {
        return;
    }
    memset(&message, 0, sizeof(message));
    message.kind = kind;
    message.value = value;
    message.stamp = board_monotonic_ticks();
    message.seq = core.seq++;
    (void)nd_amp_core0_send(core.ipc, &message);
}

static void send_policy(void)
{
    send_kind(BOARD_IPC_POLICY, (int32_t)core.threshold_ma);
}

static void print_status(void)
{
    board_console_write("rn8615 core0 state=");
    switch (nd_power_fsm_state(core.power)) {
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
    core.power = nd_power_fsm_init(&core.power_storage);
    core.threshold_ma = BOARD_DEFAULT_TRIP_MA;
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

static void poll_console(void)
{
    uint8_t byte;

    while (board_console_read_byte(&byte) == 1) {
        if (byte == '\r' || byte == '\n') {
            if (core.console_fill == 1u && core.console_line[0] == 't') {
                core.threshold_ma = core.threshold_ma == BOARD_DEFAULT_TRIP_MA
                                        ? BOARD_DEFAULT_TRIP_MA / 2u
                                        : BOARD_DEFAULT_TRIP_MA;
                send_policy();
                board_console_write("policy ");
                board_console_write(core.threshold_ma == BOARD_DEFAULT_TRIP_MA
                                        ? "60000\r\n" : "30000\r\n");
            } else if (core.console_fill == 1u && core.console_line[0] == '?') {
                print_status();
            }
            core.console_fill = 0u;
            continue;
        }
        if (core.console_fill < CONSOLE_LINE_MAX) {
            core.console_line[core.console_fill++] = (char)byte;
        }
    }
}

static void poll_ipc(void)
{
    nd_ipc_msg_t message;

    if (core.ipc == NULL) {
        return;
    }
    while (nd_amp_core0_recv(core.ipc, &message) == 1) {
        if (message.kind == BOARD_IPC_TRIP) {
            core.trips++;
            board_console_write("trip event\r\n");
        } else if (message.kind == BOARD_IPC_TELEMETRY) {
            core.telemetry++;
        }
    }
    if (nd_rn8615_mailbox_core0_pending() != 0) {
        nd_rn8615_mailbox_core0_ack();
    }
}

static void poll_lvd(void)
{
    int active = board_lvd_active();

    if ((uint8_t)active == core.lvd || core.power == NULL) {
        return;
    }
    core.lvd = (uint8_t)active;
    {
        nd_power_event_t event;

        event.kind = active ? ND_POWER_EVENT_BROWNOUT
                            : ND_POWER_EVENT_LVD_CLEARED;
        event.value = active ? ND_WAKE_BROWNOUT : 0u;
        (void)nd_power_fsm_dispatch(core.power, &event, rings_empty(&core));
    }
}

int app_poll_once(nd_app_core_t *app)
{
    (void)app;
    board_watchdog_kick();
    poll_ipc();
    poll_console();
    poll_lvd();
    if (core.tick != 0u && core.tick % TELEMETRY_TICK == 0u) {
        send_policy();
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
