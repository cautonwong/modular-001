#include "unity.h"

#include <stdint.h>
#include <string.h>

#include "components/core/rt_events/nd_rt_events.h"
#include "components/core/rt_sched/nd_rt_sched.h"
#include "components/core/rt_timing/nd_jitter_hist.h"
#include "components/core/rt_timing/nd_rt_timing.h"
#include "components/ipc/amp/dualcore.h"
#include "domains/common/brownout_delta.h"
#include "domains/common/power_fsm.h"
#include "domains/common/rtc_event.h"

/* The two MCXN947 composition roots export the same unprefixed C symbols, so
 * the CMake target compiles each app_core.c with a per-source prefix. These
 * are the resulting twin-facing entry points. */
typedef struct nd_app_core nd_app_core_t;

nd_amp_ipc_storage_t board_shared_ipc;
static uint32_t fake_ticks;
static int fake_lvd;
static int fake_core1_on;
static uint32_t fake_board_inits;

void board_init(void)
{
    fake_board_inits++;
    fake_core1_on = 1;
    memset(&board_shared_ipc, 0, sizeof(board_shared_ipc));
}

uint32_t board_hold_up_ms(void)
{
    return 20u;
}

uint32_t board_monotonic_ticks(void)
{
    return fake_ticks;
}

uint32_t board_sample_current_milliamp(uint32_t tick)
{
    (void)tick;
    return 1000u;
}

int board_core1_power(int on)
{
    fake_core1_on = on;
    return 0;
}

int board_lvd_active(void)
{
    return fake_lvd;
}

int board_comm_recv(uint8_t *buffer, uint32_t capacity)
{
    (void)buffer;
    (void)capacity;
    return 0;
}

int board_comm_send(const uint8_t *buffer, uint32_t length)
{
    (void)buffer;
    return (int)length;
}

void nd_mpu_disable_slots(uint32_t regions)
{
    (void)regions;
}

/* BMS/PCS dual-core entry points. */
nd_app_core_t *bms_app_core_instance(void);
void bms_app_init(void);
void bms_app_tick(void);
int bms_app_poll_once(nd_app_core_t *core);
int bms_app_core_sched_run(nd_app_core_t *core, uint32_t now_us,
                           uint32_t slice_us);
int bms_app_core_wdog_ready_and_reset(nd_app_core_t *core,
                                      uint32_t *stalled_mask);
size_t bms_app_core_diag_dump(nd_app_core_t *core, char *out, size_t cap);
nd_rt_sched_t *bms_app_core_sched(nd_app_core_t *core);
const nd_jitter_hist_t *bms_app_core_jitter(const nd_app_core_t *core);
const nd_rt_cycle_stats_t *bms_app_core_cycles(const nd_app_core_t *core);
nd_evt_latest_t *bms_app_core_latest(nd_app_core_t *core);
nd_power_fsm_t *bms_app_core_power(nd_app_core_t *core);

/* Edge-AI diagnostic node entry points. */
nd_app_core_t *arc_app_core_instance(void);
void arc_app_init(void);
void arc_app_tick(void);
int arc_app_poll_once(nd_app_core_t *core);
int arc_app_core_sched_run(nd_app_core_t *core, uint32_t now_us,
                           uint32_t slice_us);
int arc_app_core_wdog_ready_and_reset(nd_app_core_t *core,
                                      uint32_t *stalled_mask);
size_t arc_app_core_diag_dump(nd_app_core_t *core, char *out, size_t cap);
nd_rt_sched_t *arc_app_core_sched(nd_app_core_t *core);
const nd_jitter_hist_t *arc_app_core_jitter(const nd_app_core_t *core);
const nd_rt_cycle_stats_t *arc_app_core_cycles(const nd_app_core_t *core);
nd_evt_latest_t *arc_app_core_latest(nd_app_core_t *core);
nd_power_fsm_t *arc_app_core_power(nd_app_core_t *core);
int arc_app_core_post_event(nd_app_core_t *core, int type, uint32_t data);
int arc_app_core_npu_powered(const nd_app_core_t *core);
int arc_app_core_ai_state(const nd_app_core_t *core);
const nd_brownout_delta_t *arc_app_core_delta(const nd_app_core_t *core);

#define TEST_TASK_BIT(task) (1u << (uint32_t)(task))
#define TEST_REQUIRED_MASK 0x7u

static void reset_fakes(void)
{
    fake_ticks = 0u;
    fake_lvd = 0;
    fake_core1_on = 1;
    fake_board_inits = 0u;
    memset(&board_shared_ipc, 0, sizeof(board_shared_ipc));
}

static void assert_diag_tasks(nd_rt_sched_t *sched, const char *first,
                              const char *second, const char *third)
{
    const nd_rt_task_desc_t *desc;

    TEST_ASSERT_NOT_NULL(sched);
    TEST_ASSERT_EQUAL_UINT32(3u, nd_rt_sched_task_count(sched));
    desc = nd_rt_sched_task_desc(sched, 0u);
    TEST_ASSERT_NOT_NULL(desc);
    TEST_ASSERT_EQUAL_STRING(first, desc->name);
    desc = nd_rt_sched_task_desc(sched, 1u);
    TEST_ASSERT_NOT_NULL(desc);
    TEST_ASSERT_EQUAL_STRING(second, desc->name);
    desc = nd_rt_sched_task_desc(sched, 2u);
    TEST_ASSERT_NOT_NULL(desc);
    TEST_ASSERT_EQUAL_STRING(third, desc->name);
}

static void test_bms_scheduler_admission_watchdog_jitter_and_diag(void)
{
    nd_app_core_t *app;
    nd_rt_sched_t *sched;
    nd_rt_sched_task_stats_t stats;
    const nd_jitter_hist_t *jitter;
    const nd_rt_cycle_stats_t *cycles;
    uint32_t stalled = 0u;
    char text[512];
    size_t written;

    reset_fakes();
    bms_app_init();
    TEST_ASSERT_EQUAL_UINT32(1u, fake_board_inits);
    app = bms_app_core_instance();
    sched = bms_app_core_sched(app);
    assert_diag_tasks(sched, "IPC_MAILBOX", "MODBUS_POLL",
                      "POWER_BROWNOUT");

    /* The watchdog starts with all three progress bits missing. */
    TEST_ASSERT_EQUAL_INT(0, bms_app_core_wdog_ready_and_reset(app,
                                                               &stalled));
    TEST_ASSERT_EQUAL_UINT32(TEST_REQUIRED_MASK, stalled);

    /* First full loop admits all three tasks and completes the evidence. */
    TEST_ASSERT_EQUAL_INT(3, bms_app_core_sched_run(app, 0u, 5000u));
    for (uint32_t task = 0u; task < 3u; task++) {
        TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(sched, task,
                                                        &stats));
        TEST_ASSERT_EQUAL_UINT32(1u, stats.invocations);
    }
    TEST_ASSERT_EQUAL_INT(1, bms_app_core_wdog_ready_and_reset(app,
                                                               &stalled));
    TEST_ASSERT_EQUAL_UINT32(0u, stalled);
    TEST_ASSERT_EQUAL_INT(0, bms_app_core_sched_run(app, 0u, 5000u));

    /* Budget admission: 50 us admits none, 150 us admits only IPC_MAILBOX. */
    TEST_ASSERT_EQUAL_INT(0, bms_app_core_sched_run(app, 10000u, 50u));
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(sched, 0u, &stats));
    TEST_ASSERT_EQUAL_UINT32(1u, stats.invocations);
    TEST_ASSERT_EQUAL_INT(1, bms_app_core_sched_run(app, 10000u, 150u));
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(sched, 0u, &stats));
    TEST_ASSERT_EQUAL_UINT32(2u, stats.invocations);
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(sched, 1u, &stats));
    TEST_ASSERT_EQUAL_UINT32(1u, stats.invocations);
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(sched, 2u, &stats));
    TEST_ASSERT_EQUAL_UINT32(1u, stats.invocations);

    /* Only the two remaining tasks fed the watchdog in that pass. */
    TEST_ASSERT_EQUAL_INT(0, bms_app_core_wdog_ready_and_reset(app,
                                                               &stalled));
    TEST_ASSERT_EQUAL_UINT32(TEST_TASK_BIT(1) | TEST_TASK_BIT(2), stalled);
    TEST_ASSERT_EQUAL_INT(2, bms_app_core_sched_run(app, 10000u, 5000u));
    TEST_ASSERT_EQUAL_INT(1, bms_app_core_wdog_ready_and_reset(app,
                                                               &stalled));

    /* One production poll records cycle and jitter evidence for the attempt. */
    TEST_ASSERT_EQUAL_INT(1, bms_app_poll_once(app));
    cycles = bms_app_core_cycles(app);
    jitter = bms_app_core_jitter(app);
    TEST_ASSERT_NOT_NULL(cycles);
    TEST_ASSERT_NOT_NULL(jitter);
    TEST_ASSERT_EQUAL_UINT32(1u, cycles->invocations);
    TEST_ASSERT_EQUAL_UINT8(0u, cycles->hw_backed);
    TEST_ASSERT_EQUAL_UINT32(1u, jitter->samples);
    TEST_ASSERT_EQUAL_UINT32(10000u, jitter->budget_us);
    TEST_ASSERT_EQUAL_UINT32(0u, jitter->over_budget_count);

    written = bms_app_core_diag_dump(app, text, sizeof(text));
    TEST_ASSERT_TRUE(written > 0u);
    TEST_ASSERT_NOT_NULL(strstr(text, "diag queues=1 tasks=3"));
    TEST_ASSERT_NOT_NULL(strstr(text, "sched util_permille=50"));
    TEST_ASSERT_NOT_NULL(strstr(text, "handler[0] name=IPC_MAILBOX"));
    TEST_ASSERT_NOT_NULL(strstr(text, "handler[1] name=MODBUS_POLL"));
    TEST_ASSERT_NOT_NULL(strstr(text, "handler[2] name=POWER_BROWNOUT"));
}

static void test_bms_urgent_brownout_preempts_without_cadence(void)
{
    nd_app_core_t *app;
    nd_evt_latest_t *latest;
    uint32_t event = 0u;
    uint32_t stalled = 0u;

    reset_fakes();
    bms_app_init();
    app = bms_app_core_instance();
    latest = bms_app_core_latest(app);
    TEST_ASSERT_NOT_NULL(latest);
    TEST_ASSERT_EQUAL_INT(3, bms_app_core_sched_run(app, 0u, 5000u));
    TEST_ASSERT_EQUAL_INT(1, bms_app_core_wdog_ready_and_reset(app,
                                                               &stalled));

    /* No periodic task is due at now=0, yet LVD must run brownout_step. */
    fake_lvd = 1;
    TEST_ASSERT_EQUAL_INT(1, bms_app_poll_once(app));
    TEST_ASSERT_EQUAL_INT(ND_POWER_BROWNOUT_SAVING,
                          nd_power_fsm_state(bms_app_core_power(app)));
    TEST_ASSERT_EQUAL_INT(1, nd_evt_latest_consume(latest, &event));
    TEST_ASSERT_EQUAL_UINT32(ND_POWER_EVENT_BROWNOUT, event);
    TEST_ASSERT_EQUAL_INT(0, bms_app_core_wdog_ready_and_reset(app,
                                                               &stalled));
    TEST_ASSERT_EQUAL_UINT32(TEST_TASK_BIT(0) | TEST_TASK_BIT(1), stalled);

    fake_lvd = 0;
    TEST_ASSERT_EQUAL_INT(1, bms_app_poll_once(app));
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_LOW_POWER,
                          nd_power_fsm_state(bms_app_core_power(app)));
    /* LVD clear must publish LVD_CLEARED, not be overwritten to BROWNOUT. */
    TEST_ASSERT_EQUAL_INT(1, nd_evt_latest_consume(latest, &event));
    TEST_ASSERT_EQUAL_UINT32(ND_POWER_EVENT_LVD_CLEARED, event);
}

static void test_arc_scheduler_admission_and_urgent_event_drain(void)
{
    nd_app_core_t *app;
    nd_rt_sched_t *sched;
    nd_rt_sched_task_stats_t stats;
    const nd_jitter_hist_t *jitter;
    const nd_rt_cycle_stats_t *cycles;
    uint32_t stalled = 0u;
    char text[512];

    reset_fakes();
    arc_app_init();
    app = arc_app_core_instance();
    sched = arc_app_core_sched(app);
    assert_diag_tasks(sched, "NPU_EVENTS", "AI_INFERENCE", "IPC_POWER");

    TEST_ASSERT_EQUAL_INT(0, arc_app_core_wdog_ready_and_reset(app,
                                                               &stalled));
    TEST_ASSERT_EQUAL_UINT32(TEST_REQUIRED_MASK, stalled);
    TEST_ASSERT_EQUAL_INT(3, arc_app_core_sched_run(app, 0u, 5000u));
    for (uint32_t task = 0u; task < 3u; task++) {
        TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(sched, task,
                                                        &stats));
        TEST_ASSERT_EQUAL_UINT32(1u, stats.invocations);
    }
    TEST_ASSERT_EQUAL_INT(1, arc_app_core_wdog_ready_and_reset(app,
                                                               &stalled));

    /* Admission budget splits exactly like the BMS target. */
    TEST_ASSERT_EQUAL_INT(0, arc_app_core_sched_run(app, 10000u, 50u));
    TEST_ASSERT_EQUAL_INT(1, arc_app_core_sched_run(app, 10000u, 150u));
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(sched, 1u, &stats));
    TEST_ASSERT_EQUAL_UINT32(1u, stats.invocations);
    TEST_ASSERT_EQUAL_INT(0, arc_app_core_wdog_ready_and_reset(app,
                                                               &stalled));
    TEST_ASSERT_EQUAL_UINT32(TEST_TASK_BIT(1) | TEST_TASK_BIT(2), stalled);

    /* A posted event must drain at the top of the loop even with no due
     * cadence task, and still feed the watchdog evidence bit. */
    TEST_ASSERT_EQUAL_INT(0, arc_app_core_post_event(app, EVT_CLOCK_FAULT,
                                                     ND_WAKE_CLOCK_FAULT));
    TEST_ASSERT_TRUE(arc_app_core_diag_dump(app, text, sizeof(text)) > 0u);
    TEST_ASSERT_NOT_NULL(strstr(text, "queue[1] depth=8 current=1"));
    TEST_ASSERT_EQUAL_INT(0, arc_app_core_sched_run(app, 0u, 5000u));
    TEST_ASSERT_TRUE(arc_app_core_diag_dump(app, text, sizeof(text)) > 0u);
    TEST_ASSERT_NOT_NULL(strstr(text, "queue[1] depth=8 current=0"));
    TEST_ASSERT_EQUAL_INT(0, arc_app_core_wdog_ready_and_reset(app,
                                                               &stalled));
    TEST_ASSERT_EQUAL_UINT32(TEST_TASK_BIT(1) | TEST_TASK_BIT(2), stalled);

    TEST_ASSERT_EQUAL_INT(1, arc_app_poll_once(app));
    cycles = arc_app_core_cycles(app);
    jitter = arc_app_core_jitter(app);
    TEST_ASSERT_NOT_NULL(cycles);
    TEST_ASSERT_NOT_NULL(jitter);
    TEST_ASSERT_EQUAL_UINT32(1u, cycles->invocations);
    TEST_ASSERT_EQUAL_UINT8(0u, cycles->hw_backed);
    TEST_ASSERT_EQUAL_UINT32(1u, jitter->samples);
    TEST_ASSERT_EQUAL_UINT32(10000u, jitter->budget_us);
}

static void test_arc_urgent_brownout_gates_npu_before_delta_commit(void)
{
    nd_app_core_t *app;
    nd_evt_latest_t *latest;
    nd_power_fsm_t *power;
    uint32_t event = 0u;
    uint32_t stalled = 0u;

    reset_fakes();
    arc_app_init();
    app = arc_app_core_instance();
    power = arc_app_core_power(app);
    TEST_ASSERT_NOT_NULL(power);

    /* Drive the async AI runner to AI_WAIT_NPU_IRQ with the NPU rail on. */
    for (uint32_t tick = 0u; tick < 1000u; tick++) {
        arc_app_tick();
    }
    TEST_ASSERT_EQUAL_INT(3, arc_app_core_sched_run(app, 0u, 5000u));
    TEST_ASSERT_EQUAL_INT(1, arc_app_core_wdog_ready_and_reset(app,
                                                               &stalled));
    TEST_ASSERT_EQUAL_INT(3, arc_app_core_sched_run(app, 10000u, 5000u));
    TEST_ASSERT_EQUAL_INT(3, arc_app_core_sched_run(app, 20000u, 5000u));
    TEST_ASSERT_EQUAL_INT(1, arc_app_core_wdog_ready_and_reset(app,
                                                               &stalled));
    TEST_ASSERT_EQUAL_INT(1, arc_app_core_npu_powered(app));
    TEST_ASSERT_EQUAL_INT(3, arc_app_core_ai_state(app)); /* WAIT_NPU_IRQ */

    /* Urgent brownout from LVD: NPU power-off, NPU fault, delta seal and
     * FSM saving state all happen immediately (no cadence wait). */
    latest = arc_app_core_latest(app);
    TEST_ASSERT_NOT_NULL(latest);
    fake_lvd = 1;
    (void)arc_app_core_sched_run(app, 30000u, 5000u);
    TEST_ASSERT_EQUAL_INT(0, arc_app_core_npu_powered(app));
    TEST_ASSERT_TRUE(arc_app_core_ai_state(app) != 3);
    TEST_ASSERT_TRUE((nd_power_fsm_mask(power) & ND_ACTIVE_NPU) == 0u);
    TEST_ASSERT_EQUAL_INT(ND_POWER_BROWNOUT_SAVING,
                          nd_power_fsm_state(power));
    TEST_ASSERT_EQUAL_INT(1,
                          nd_brownout_delta_valid(arc_app_core_delta(app)));
    TEST_ASSERT_EQUAL_INT(1, nd_evt_latest_consume(latest, &event));
    TEST_ASSERT_EQUAL_UINT32(EVT_BROWNOUT, event);

    /* Clearing LVD releases the hold and resumes low-power operation without
     * overwriting the latest event back to BROWNOUT. */
    fake_lvd = 0;
    (void)arc_app_core_sched_run(app, 40000u, 5000u);
    TEST_ASSERT_EQUAL_INT(ND_POWER_RUN_LOW_POWER,
                          nd_power_fsm_state(power));
    TEST_ASSERT_EQUAL_INT(0, nd_evt_latest_consume(latest, &event));
}

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_bms_scheduler_admission_watchdog_jitter_and_diag);
    RUN_TEST(test_bms_urgent_brownout_preempts_without_cadence);
    RUN_TEST(test_arc_scheduler_admission_and_urgent_event_drain);
    RUN_TEST(test_arc_urgent_brownout_gates_npu_before_delta_commit);
    return UNITY_END();
}
