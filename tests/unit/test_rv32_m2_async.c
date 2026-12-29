#include "unity.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/core/rt_events/nd_rt_events.h"
#include "components/ipc/amp/dualcore.h"
#include "domains/common/power_fsm.h"

#define app_core_instance rn8615_app_core_instance
#define app_init rn8615_app_init
#define app_tick rn8615_app_tick
#define app_poll_once rn8615_app_poll_once
#define app_core_active_mask rn8615_app_core_active_mask
#define app_core_rings_empty rn8615_app_core_rings_empty
#define app_core_sched_run rn8615_app_core_sched_run
#define app_core_power_state rn8615_app_core_power_state
#define app_core_latest_take rn8615_app_core_latest_take
#define app_core_jitter rn8615_app_core_jitter
#define app_core_timing rn8615_app_core_timing
#define app_core_wdog_ready_and_reset rn8615_app_core_wdog_ready_and_reset
#define app_core_diag_dump rn8615_app_core_diag_dump
#include "targets/energy_control/rn8615_dualcore/core0/hfp_rtos_app.h"
#undef app_core_instance
#undef app_init
#undef app_tick
#undef app_poll_once
#undef app_core_active_mask
#undef app_core_rings_empty
#undef app_core_sched_run
#undef app_core_power_state
#undef app_core_latest_take
#undef app_core_jitter
#undef app_core_timing
#undef app_core_wdog_ready_and_reset
#undef app_core_diag_dump

#define app_core_instance rnc406_app_core_instance
#define app_init rnc406_app_init
#define app_tick rnc406_app_tick
#define app_poll_once rnc406_app_poll_once
#define app_received rnc406_app_received
#define app_ready rnc406_app_ready
#define app_core_active_mask rnc406_app_core_active_mask
#define app_core_rings_empty rnc406_app_core_rings_empty
#define app_core_sched_run rnc406_app_core_sched_run
#define app_core_latest_take rnc406_app_core_latest_take
#define app_core_jitter rnc406_app_core_jitter
#define app_core_timing rnc406_app_core_timing
#define app_core_wdog_ready_and_reset rnc406_app_core_wdog_ready_and_reset
#define app_core_diag_dump rnc406_app_core_diag_dump
#include "targets/edge_ai/rnc406_ref/core0/app_core.h"
#undef app_core_instance
#undef app_init
#undef app_tick
#undef app_poll_once
#undef app_received
#undef app_ready
#undef app_core_active_mask
#undef app_core_rings_empty
#undef app_core_sched_run
#undef app_core_latest_take
#undef app_core_jitter
#undef app_core_timing
#undef app_core_wdog_ready_and_reset
#undef app_core_diag_dump

#define TEST_BOARD_IPC_TRIP 0x2002u

nd_amp_ipc_storage_t board_shared_ipc;
nd_amp_ipc_storage_t s_shared_ipc;

static int g_lvd_active;
static const char *g_console_input;
static size_t g_console_position;
static uint32_t g_watchdog_kicks;
static uint32_t g_monotonic_ticks;
static uint32_t g_core1_releases;
static uint32_t g_rn_wdt_starts;
static uint32_t g_rn_wdt_kicks;
static uint32_t g_rn_doorbells;

void board_init(void)
{
    g_core1_releases++;
}

uint32_t board_hold_up_ms(void)
{
    return 20u;
}

uint32_t board_monotonic_ticks(void)
{
    return g_monotonic_ticks;
}

uint32_t board_sample_current_milliamp(uint32_t tick)
{
    return tick;
}

void board_console_write(const char *text)
{
    (void)text;
}

int board_console_read_byte(uint8_t *byte)
{
    char next;

    if (byte == NULL || g_console_input == NULL) {
        return 0;
    }
    next = g_console_input[g_console_position];
    if (next == '\0') {
        return 0;
    }
    *byte = (uint8_t)next;
    g_console_position++;
    return 1;
}

void board_watchdog_kick(void)
{
    g_watchdog_kicks++;
}

int board_core1_release(void)
{
    g_core1_releases++;
    return 0;
}

int board_core1_hold(void)
{
    return 0;
}

int board_lvd_active(void)
{
    return g_lvd_active;
}

int nd_rn8615_mailbox_core0_pending(void)
{
    return 0;
}

void nd_rn8615_mailbox_core0_ack(void)
{
}

int nd_rnc406_release_core1(void)
{
    g_core1_releases++;
    return 0;
}

int nd_rnc406_wdt_start(uint32_t timeout_ms)
{
    (void)timeout_ms;
    g_rn_wdt_starts++;
    return 0;
}

void nd_rnc406_wdt_kick(void)
{
    g_rn_wdt_kicks++;
}

void nd_rnc406_doorbell(int target, uint32_t info)
{
    (void)target;
    (void)info;
    g_rn_doorbells++;
}

int nd_rnc406_doorbell_take(int target)
{
    (void)target;
    return 1;
}

void nd_port_ipc_doorbell_ring(void)
{
    g_rn_doorbells++;
}

static void reset_rn8615(void)
{
    g_lvd_active = 0;
    g_console_input = NULL;
    g_console_position = 0u;
    g_watchdog_kicks = 0u;
    g_monotonic_ticks = 0u;
    g_core1_releases = 0u;
    rn8615_app_init();
}

static void test_rn8615_scheduler_watchdog_and_diag(void)
{
    nd_app_core_t *core = rn8615_app_core_instance();
    nd_rt_cycle_stats_t cycle;
    nd_rt_crit_stats_t crit;
    nd_jitter_hist_t jitter;
    uint32_t stalled = 0xFFFFFFFFu;
    char text[1024];

    reset_rn8615();
    TEST_ASSERT_NOT_NULL(core);
    TEST_ASSERT_EQUAL_UINT32(ND_ACTIVE_IPC,
                             rn8615_app_core_active_mask(core));
    TEST_ASSERT_EQUAL_INT((int)ND_POWER_RUN_FULL,
                          rn8615_app_core_power_state(core));
    TEST_ASSERT_TRUE(rn8615_app_core_rings_empty(core));

    TEST_ASSERT_TRUE(rn8615_app_core_diag_dump(core, text,
                                               sizeof(text)) > 0u);
    TEST_ASSERT_NOT_NULL(strstr(text, "diag queues=2 tasks=3"));
    TEST_ASSERT_NOT_NULL(strstr(text, "queue[0] depth=8"));
    TEST_ASSERT_NOT_NULL(strstr(text, "queue[1] depth=8"));
    TEST_ASSERT_NOT_NULL(strstr(text, "handler[0] name=IPC_MAILBOX"));
    TEST_ASSERT_NOT_NULL(strstr(text, "handler[1] name=CONSOLE_POLL"));
    TEST_ASSERT_NOT_NULL(strstr(text, "handler[2] name=POWER_BROWNOUT"));
    TEST_ASSERT_NOT_NULL(strstr(text, "dropped=0"));
    TEST_ASSERT_EQUAL_UINT32(0u,
        (uint32_t)rn8615_app_core_diag_dump(NULL, text, sizeof(text)));

    /* One queued frame exercises the critical-section timing window. */
    {
        nd_amp_ipc_t *ipc = nd_amp_ipc_attach(&board_shared_ipc);
        nd_ipc_msg_t message = {0};

        TEST_ASSERT_NOT_NULL(ipc);
        message.kind = 7u;
        TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_send(ipc, &message));
    }

    TEST_ASSERT_EQUAL_INT(0, rn8615_app_core_wdog_ready_and_reset(
                                 core, &stalled));
    TEST_ASSERT_EQUAL_UINT32(0x7u, stalled);
    TEST_ASSERT_EQUAL_INT(0, rn8615_app_core_sched_run(core, 0u, 50u));
    TEST_ASSERT_EQUAL_INT(0, rn8615_app_core_wdog_ready_and_reset(
                                 core, &stalled));
    TEST_ASSERT_EQUAL_UINT32(0x7u, stalled);

    /* 150 us admits at most one 100 us task: after charging the declared
     * 100 us, only 50 us remains, so a second 100 us task cannot pass. */
    TEST_ASSERT_EQUAL_INT(1, rn8615_app_core_sched_run(core, 0u, 150u));
    TEST_ASSERT_EQUAL_INT(0, rn8615_app_core_timing(core, &cycle, &crit));
    TEST_ASSERT_EQUAL_UINT32(1u, cycle.invocations);
    stalled = 0u;
    TEST_ASSERT_EQUAL_INT(0, rn8615_app_core_wdog_ready_and_reset(
                                 core, &stalled));
    TEST_ASSERT_EQUAL_UINT32(0x5u, stalled);
    /* A fresh slice admits the remaining POWER_BROWNOUT and IPC_MAILBOX. */
    TEST_ASSERT_EQUAL_INT(2, rn8615_app_core_sched_run(core, 0u, 5000u));
    stalled = 0xFFFFFFFFu;
    TEST_ASSERT_EQUAL_INT(1, rn8615_app_core_wdog_ready_and_reset(
                                 core, &stalled));
    TEST_ASSERT_EQUAL_UINT32(0u, stalled);
    TEST_ASSERT_EQUAL_INT(0, rn8615_app_core_sched_run(core, 0u, 5000u));

    TEST_ASSERT_EQUAL_INT(0, rn8615_app_core_timing(core, &cycle, &crit));
    TEST_ASSERT_EQUAL_UINT32(3u, cycle.invocations);
    TEST_ASSERT_EQUAL_UINT8(0u, cycle.hw_backed);
    TEST_ASSERT_EQUAL_UINT32(0u, crit.invocations);
    TEST_ASSERT_EQUAL_INT(0, rn8615_app_core_jitter(core, &jitter));
    TEST_ASSERT_EQUAL_UINT32(3u, jitter.samples);
    TEST_ASSERT_EQUAL_UINT32(10000u, jitter.budget_us);

    /* Watchdog kick is only issued once all three progress bits are seen. */
    reset_rn8615();
    core = rn8615_app_core_instance();
    rn8615_app_tick();
    TEST_ASSERT_EQUAL_INT(0, rn8615_app_poll_once(core));
    TEST_ASSERT_EQUAL_UINT32(1u, g_watchdog_kicks);
    TEST_ASSERT_EQUAL_INT(0, rn8615_app_poll_once(core));
    TEST_ASSERT_EQUAL_UINT32(1u, g_watchdog_kicks);
}

static void test_rn8615_lvd_emergency_and_latest_clear(void)
{
    nd_app_core_t *core = rn8615_app_core_instance();
    nd_rt_cycle_stats_t cycle;
    nd_rt_crit_stats_t crit;
    uint32_t latest = 0u;

    reset_rn8615();
    core = rn8615_app_core_instance();
    rn8615_app_tick();
    TEST_ASSERT_EQUAL_INT(0, rn8615_app_poll_once(core));
    TEST_ASSERT_EQUAL_UINT32(1u, g_watchdog_kicks);
    TEST_ASSERT_EQUAL_INT(0, rn8615_app_core_latest_take(core, &latest));

    /* LVD changes between two scheduler periods; app_poll_once must run the
     * emergency transition immediately even though no task is due. */
    g_lvd_active = 1;
    TEST_ASSERT_EQUAL_INT(0, rn8615_app_poll_once(core));
    TEST_ASSERT_EQUAL_INT((int)ND_POWER_BROWNOUT_SAVING,
                          rn8615_app_core_power_state(core));
    TEST_ASSERT_EQUAL_UINT32(1u, g_watchdog_kicks);
    TEST_ASSERT_EQUAL_INT(1, rn8615_app_core_latest_take(core, &latest));
    TEST_ASSERT_EQUAL_UINT32((uint32_t)ND_POWER_EVENT_BROWNOUT, latest);

    /* Clearing LVD must publish LVD_CLEARED and leave BROWNOUT_SAVING, and
     * a later scheduled poll must not overwrite latest back to BROWNOUT. */
    g_lvd_active = 0;
    TEST_ASSERT_EQUAL_INT(0, rn8615_app_poll_once(core));
    TEST_ASSERT_EQUAL_INT((int)ND_POWER_RUN_LOW_POWER,
                          rn8615_app_core_power_state(core));
    TEST_ASSERT_EQUAL_INT(1, rn8615_app_core_latest_take(core, &latest));
    TEST_ASSERT_EQUAL_UINT32((uint32_t)ND_POWER_EVENT_LVD_CLEARED, latest);
    TEST_ASSERT_NOT_EQUAL((uint32_t)ND_POWER_EVENT_BROWNOUT, latest);
    TEST_ASSERT_EQUAL_INT(0, rn8615_app_core_latest_take(core, &latest));
    TEST_ASSERT_EQUAL_INT(0, rn8615_app_core_timing(core, &cycle, &crit));
    TEST_ASSERT_EQUAL_UINT32(2u, crit.invocations);

    rn8615_app_tick();
    TEST_ASSERT_EQUAL_INT(0, rn8615_app_poll_once(core));
    TEST_ASSERT_EQUAL_UINT32(2u, g_watchdog_kicks);
    TEST_ASSERT_EQUAL_INT((int)ND_POWER_RUN_LOW_POWER,
                          rn8615_app_core_power_state(core));
    TEST_ASSERT_EQUAL_INT(0, rn8615_app_core_latest_take(core, &latest));
}

static void test_rn8615_queue_dropped_is_real(void)
{
    nd_app_core_t *core;
    nd_amp_ipc_t *ipc;
    nd_ipc_msg_t message = {0};
    char text[1024];

    reset_rn8615();
    core = rn8615_app_core_instance();
    ipc = nd_amp_ipc_attach(&board_shared_ipc);
    TEST_ASSERT_NOT_NULL(ipc);
    message.kind = TEST_BOARD_IPC_TRIP;
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_send(ipc, &message));
    rn8615_app_tick();
    TEST_ASSERT_EQUAL_INT(0, rn8615_app_poll_once(core));

    TEST_ASSERT_TRUE(rn8615_app_core_diag_dump(core, text,
                                               sizeof(text)) > 0u);
    TEST_ASSERT_NOT_NULL(strstr(text, "queue[0] depth=8 current=0 "
                                     "high_watermark=0 rx=0 dropped=0"));
    TEST_ASSERT_NOT_NULL(strstr(text, "queue[1] depth=8 current=0 "
                                     "high_watermark=1 rx=1 dropped=0"));

    /* Nine policy frames fill the eight-slot ring; only the ninth real
     * enqueue failure increments queue[0].dropped. */
    for (uint32_t i = 0u; i < 899u; i++) {
        rn8615_app_tick();
        TEST_ASSERT_EQUAL_INT(0, rn8615_app_poll_once(core));
    }
    TEST_ASSERT_TRUE(rn8615_app_core_diag_dump(core, text,
                                               sizeof(text)) > 0u);
    TEST_ASSERT_NOT_NULL(strstr(text, "queue[0] depth=8 current=8 "
                                     "high_watermark=8 rx=8 dropped=1"));
    TEST_ASSERT_NOT_NULL(strstr(text, "queue[1] depth=8 current=0 "
                                     "high_watermark=1 rx=1 dropped=0"));
}

static void test_rnc406_scheduler_ipc_and_diag(void)
{
    nd_app_core_t *core;
    nd_rt_cycle_stats_t cycle;
    nd_rt_crit_stats_t crit;
    nd_jitter_hist_t jitter;
    nd_amp_ipc_t *ipc;
    nd_ipc_msg_t message = {0};
    uint32_t stalled = 0u;
    uint32_t latest = 0u;
    char text[768];

    TEST_ASSERT_EQUAL_INT(0, rnc406_app_init());
    TEST_ASSERT_EQUAL_INT(0, rnc406_app_init());
    TEST_ASSERT_EQUAL_INT(1, rnc406_app_ready());
    TEST_ASSERT_EQUAL_UINT32(1u, g_rn_wdt_starts);
    core = rnc406_app_core_instance();
    TEST_ASSERT_NOT_NULL(core);
    TEST_ASSERT_EQUAL_UINT32(1u, rnc406_app_core_active_mask(core));
    TEST_ASSERT_TRUE(rnc406_app_core_rings_empty(core));

    TEST_ASSERT_TRUE(rnc406_app_core_diag_dump(core, text,
                                               sizeof(text)) > 0u);
    TEST_ASSERT_NOT_NULL(strstr(text, "diag queues=2 tasks=2"));
    TEST_ASSERT_NOT_NULL(strstr(text, "handler[0] name=IPC_MAILBOX"));
    TEST_ASSERT_NOT_NULL(strstr(text, "handler[1] name=HEARTBEAT_TX"));
    TEST_ASSERT_NOT_NULL(strstr(text, "queue[0] depth=8"));
    TEST_ASSERT_NOT_NULL(strstr(text, "queue[1] depth=8"));

    TEST_ASSERT_EQUAL_INT(0, rnc406_app_core_sched_run(core, 0u, 50u));
    TEST_ASSERT_EQUAL_INT(0, rnc406_app_core_wdog_ready_and_reset(
                                 core, &stalled));
    TEST_ASSERT_EQUAL_UINT32(0x3u, stalled);
    /* 150 us admits at most one 100 us task; the other needs a new slice. */
    TEST_ASSERT_EQUAL_INT(1, rnc406_app_core_sched_run(core, 0u, 150u));
    TEST_ASSERT_EQUAL_INT(0, rnc406_app_core_timing(core, &cycle, &crit));
    TEST_ASSERT_EQUAL_UINT32(1u, cycle.invocations);
    stalled = 0u;
    TEST_ASSERT_EQUAL_INT(0, rnc406_app_core_wdog_ready_and_reset(
                                 core, &stalled));
    TEST_ASSERT_EQUAL_UINT32(0x2u, stalled);
    TEST_ASSERT_EQUAL_INT(1, rnc406_app_core_sched_run(core, 0u, 5000u));
    stalled = 0xFFFFFFFFu;
    TEST_ASSERT_EQUAL_INT(1, rnc406_app_core_wdog_ready_and_reset(
                                 core, &stalled));
    TEST_ASSERT_EQUAL_UINT32(0u, stalled);
    TEST_ASSERT_EQUAL_INT(0, rnc406_app_core_sched_run(core, 0u, 5000u));

    TEST_ASSERT_EQUAL_INT(0, rnc406_app_core_timing(core, &cycle, &crit));
    TEST_ASSERT_EQUAL_UINT32(2u, cycle.invocations);
    TEST_ASSERT_EQUAL_UINT8(0u, cycle.hw_backed);
    TEST_ASSERT_EQUAL_INT(0, rnc406_app_core_jitter(core, &jitter));
    TEST_ASSERT_EQUAL_UINT32(2u, jitter.samples);
    TEST_ASSERT_EQUAL_UINT32(10000u, jitter.budget_us);

    ipc = nd_amp_ipc_attach(&s_shared_ipc);
    TEST_ASSERT_NOT_NULL(ipc);
    message.kind = 7u;
    message.value = 42;
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_send(ipc, &message));
    rnc406_app_tick();
    rnc406_app_tick();
    TEST_ASSERT_EQUAL_INT(0, rnc406_app_poll_once());
    TEST_ASSERT_EQUAL_UINT32(1u, rnc406_app_received());
    TEST_ASSERT_TRUE(g_rn_wdt_kicks > 0u);
    TEST_ASSERT_EQUAL_INT(1, rnc406_app_core_latest_take(core, &latest));
    TEST_ASSERT_EQUAL_UINT32(7u, latest);
    TEST_ASSERT_EQUAL_INT(0, rnc406_app_core_latest_take(core, &latest));

    /* Fill the eight-slot Core0->Core1 ring; only the real ninth send
     * failure increments dropped. Received frames never become drops. */
    for (uint32_t now_us = 20000u; now_us <= 80000u; now_us += 10000u) {
        TEST_ASSERT_EQUAL_INT(2, rnc406_app_core_sched_run(
                                     core, now_us, 5000u));
    }
    TEST_ASSERT_TRUE(rnc406_app_core_diag_dump(core, text,
                                               sizeof(text)) > 0u);
    TEST_ASSERT_NOT_NULL(strstr(text, "queue[0] depth=8 current=8 "
                                     "high_watermark=8 rx=8 dropped=1"));
    TEST_ASSERT_NOT_NULL(strstr(text, "queue[1] depth=8 current=0 "
                                     "high_watermark=1 rx=1 dropped=0"));
}

void setUp(void)
{
}

void tearDown(void)
{
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_rn8615_scheduler_watchdog_and_diag);
    RUN_TEST(test_rn8615_lvd_emergency_and_latest_clear);
    RUN_TEST(test_rn8615_queue_dropped_is_real);
    RUN_TEST(test_rnc406_scheduler_ipc_and_diag);
    return UNITY_END();
}
