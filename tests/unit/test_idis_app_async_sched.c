#include "unity.h"

#include <stdint.h>
#include <string.h>

#include "components/core/rt_events/nd_rt_events.h"
#include "components/core/rt_sched/nd_rt_sched.h"
#include "components/storage/queue/nd_store_queue.h"
#include "targets/metering/idis_single/app/app_core.h"

static uint32_t raw_counter;
static uint32_t meter_calls;
static int write_start_calls;
static int write_step_calls;
static int write_steps_to_finish;
static uint32_t step_ticks;

uint32_t nd_v85xxp_lptim_raw(void)
{
    return raw_counter;
}

int nd_v85xxp_lptim_is_lse(void)
{
    return 1;
}

void idis_app_meter_periodic(void)
{
    meter_calls++;
}

static int fake_write_start(void *ctx, uint8_t device_id, uint32_t offset,
                            const uint8_t *buf, uint16_t len, uint32_t now_us)
{
    (void)ctx;
    (void)device_id;
    (void)offset;
    (void)buf;
    (void)len;
    (void)now_us;
    write_start_calls++;
    return 0;
}

static int fake_write_step(void *ctx, uint32_t now_us)
{
    (void)ctx;
    (void)now_us;
    write_step_calls++;
    raw_counter += step_ticks;
    if (write_step_calls >= write_steps_to_finish) {
        return 1;
    }
    return 0;
}

static int fake_erase_start(void *ctx, uint8_t device_id, uint32_t offset,
                            uint32_t len, uint32_t now_us)
{
    (void)ctx;
    (void)device_id;
    (void)offset;
    (void)len;
    (void)now_us;
    return -1;
}

static int fake_erase_step(void *ctx, uint32_t now_us)
{
    (void)ctx;
    (void)now_us;
    return -1;
}

static const nd_store_queue_port_t fake_port = {
    .ctx = NULL,
    .write_start = fake_write_start,
    .write_step = fake_write_step,
    .erase_start = fake_erase_start,
    .erase_step = fake_erase_step,
};

static void submit_write(nd_store_queue_t *queue, uint8_t *buffer)
{
    nd_store_queue_request_t request = {
        .device_id = 0u,
        .op = ND_STORE_OP_WRITE,
        .tier = ND_STORE_TIER_S2,
        .full_policy = ND_STORE_POLICY_COALESCE,
        .key_hash = 0x1234u,
        .offset = 0x100u,
        .len = 4u,
        .caller_buf = buffer,
        .generation = 1u,
        .done_event_id = 1u,
    };
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(queue, &request));
}

static void test_scheduler_cycles_admits_and_accounts_tasks(void)
{
    nd_app_core_t core;
    nd_rt_sched_task_stats_t stats;

    memset(&core, 0, sizeof(core));
    raw_counter = 0u;
    meter_calls = 0u;
    app_core_init(&core);
    TEST_ASSERT_NOT_NULL(core.sched);
    TEST_ASSERT_EQUAL_UINT32(3u, nd_rt_sched_task_count(core.sched));
    TEST_ASSERT_EQUAL_UINT32(APP_CORE_TASK_REQUIRED_MASK,
                             core.wdog.required_mask);
    TEST_ASSERT_EQUAL_INT(3, app_core_sched_run(&core, 0u, 5000u));
    TEST_ASSERT_EQUAL_UINT32(1u, meter_calls);
    for (uint32_t task = 0u; task < APP_CORE_TASK_COUNT; task++) {
        TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(core.sched, task,
                                                        &stats));
        TEST_ASSERT_EQUAL_UINT32(1u, stats.invocations);
    }
    TEST_ASSERT_EQUAL_INT(0, app_core_sched_run(&core, 0u, 5000u));

    /* Budget admission: 50 us admits nothing, 150 us admits only EVENTS. */
    TEST_ASSERT_EQUAL_INT(0, app_core_sched_run(&core, 10000u, 50u));
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(core.sched, 0u, &stats));
    TEST_ASSERT_EQUAL_UINT32(1u, stats.invocations);
    TEST_ASSERT_EQUAL_INT(1, app_core_sched_run(&core, 10000u, 150u));
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(core.sched, 0u, &stats));
    TEST_ASSERT_EQUAL_UINT32(2u, stats.invocations);
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(core.sched, 1u, &stats));
    TEST_ASSERT_EQUAL_UINT32(1u, stats.invocations);
    TEST_ASSERT_EQUAL_INT(1, app_core_sched_run(&core, 10000u, 5000u));
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(core.sched, 1u, &stats));
    TEST_ASSERT_EQUAL_UINT32(2u, stats.invocations);

    /* METER_PERIODIC is due on the one-second boundary. */
    TEST_ASSERT_EQUAL_INT(3, app_core_sched_run(&core, 1000000u, 5000u));
    TEST_ASSERT_EQUAL_UINT32(2u, meter_calls);
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(core.sched, 2u, &stats));
    TEST_ASSERT_EQUAL_UINT32(2u, stats.invocations);
}


static void test_urgent_event_drains_without_waiting_for_period(void)
{
    nd_app_core_t core;
    uint32_t stalled = 0u;

    memset(&core, 0, sizeof(core));
    raw_counter = 0u;
    app_core_init(&core);
    TEST_ASSERT_EQUAL_INT(3, app_core_sched_run(&core, 0u, 5000u));
    TEST_ASSERT_EQUAL_INT(1, app_core_wdog_ready_and_reset(&core, &stalled));
    TEST_ASSERT_EQUAL_INT(0, app_core_post_from_isr(&core, EVT_CLOCK_FAULT,
                                                    ND_WAKE_CLOCK_FAULT));
    TEST_ASSERT_EQUAL_INT(0, app_core_rings_empty(&core));
    TEST_ASSERT_EQUAL_INT(0, app_core_sched_run(&core, 0u, 5000u));
    TEST_ASSERT_EQUAL_INT(1, app_core_rings_empty(&core));
    TEST_ASSERT_TRUE((core.wdog.seen_mask
                      & APP_CORE_TASK_BIT(APP_CORE_TASK_EVENTS_POLL)) != 0u);
    TEST_ASSERT_EQUAL_INT(1, core.latest.dirty);
}

static void test_async_storage_completes_through_storage_step(void)
{
    nd_app_core_t core;
    nd_store_queue_storage_t storage;
    nd_store_queue_config_t config = {
        .port = &fake_port,
        .depth = ND_STORE_QUEUE_MAX_DEPTH,
        .preerase_sectors = 0u,
        .erase_device_id = 0u,
        .sector_size = 0u,
        .sector_base = 0u,
    };
    uint8_t buffer[4] = {1u, 2u, 3u, 4u};

    memset(&core, 0, sizeof(core));
    raw_counter = 0u;
    write_start_calls = 0;
    write_step_calls = 0;
    write_steps_to_finish = 2;
    step_ticks = 0u;
    app_core_init(&core);
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    TEST_ASSERT_NOT_NULL(queue);
    app_core_bind_store_queue(&core, queue);
    TEST_ASSERT_EQUAL_INT(1, app_core_can_sleep(&core));
    submit_write(queue, buffer);
    TEST_ASSERT_EQUAL_INT(0, app_core_can_sleep(&core));

    TEST_ASSERT_EQUAL_INT(3, app_core_sched_run(&core, 0u, 5000u));
    TEST_ASSERT_EQUAL_INT(1, write_start_calls);
    TEST_ASSERT_EQUAL_INT(1, nd_store_queue_active(queue));
    TEST_ASSERT_EQUAL_INT(0, app_core_can_sleep(&core));
    TEST_ASSERT_EQUAL_INT(2, app_core_sched_run(&core, 10000u, 5000u));
    TEST_ASSERT_EQUAL_INT(1, write_step_calls);
    TEST_ASSERT_EQUAL_INT(0, app_core_can_sleep(&core));
    TEST_ASSERT_EQUAL_INT(2, app_core_sched_run(&core, 20000u, 5000u));
    TEST_ASSERT_EQUAL_INT(2, write_step_calls);
    TEST_ASSERT_EQUAL_INT(1, nd_store_queue_empty(queue));
    TEST_ASSERT_EQUAL_INT(1, app_core_can_sleep(&core));
    TEST_ASSERT_EQUAL_UINT32(1u << 1u, nd_store_queue_done_events(queue));
    uint8_t done_id = 0u;
    uint16_t generation = 0u;
    int status = -1;
    TEST_ASSERT_EQUAL_INT(1, nd_store_queue_poll_done(queue, &done_id,
                                                      &generation, &status));
    TEST_ASSERT_EQUAL_UINT8(1u, done_id);
    TEST_ASSERT_EQUAL_UINT16(1u, generation);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, status);
}

static void test_finish_accounts_measured_overrun(void)
{
    nd_app_core_t core;
    nd_store_queue_storage_t storage;
    nd_store_queue_config_t config = {
        .port = &fake_port,
        .depth = ND_STORE_QUEUE_MAX_DEPTH,
        .preerase_sectors = 0u,
        .erase_device_id = 0u,
        .sector_size = 0u,
        .sector_base = 0u,
    };
    uint8_t buffer[4] = {9u, 8u, 7u, 6u};
    nd_rt_sched_task_stats_t stats;

    memset(&core, 0, sizeof(core));
    raw_counter = 0u;
    write_start_calls = 0;
    write_step_calls = 0;
    write_steps_to_finish = 1;
    step_ticks = 10u;
    app_core_init(&core);
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    TEST_ASSERT_NOT_NULL(queue);
    app_core_bind_store_queue(&core, queue);
    submit_write(queue, buffer);
    TEST_ASSERT_EQUAL_INT(3, app_core_sched_run(&core, 0u, 5000u));
    TEST_ASSERT_EQUAL_INT(2, app_core_sched_run(&core, 10000u, 5000u));
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(core.sched, 1u, &stats));
    TEST_ASSERT_EQUAL_UINT32(1u, stats.overrun);
    TEST_ASSERT_TRUE((stats.max_us > 200u));
    TEST_ASSERT_EQUAL_UINT32(stats.max_us, stats.peak_us);
    TEST_ASSERT_TRUE((nd_rt_sched_flags(core.sched)
                      & (uint32_t)ND_RT_OVERBUDGET_WARN) != 0u);
}

static void test_watchdog_stalled_mask_and_recovery(void)
{
    nd_app_core_t core;
    uint32_t stalled = 0xFFFFFFFFu;

    memset(&core, 0, sizeof(core));
    raw_counter = 0u;
    meter_calls = 0u;
    app_core_init(&core);
    TEST_ASSERT_EQUAL_INT(0, app_core_wdog_ready_and_reset(&core, &stalled));
    TEST_ASSERT_EQUAL_UINT32(APP_CORE_TASK_REQUIRED_MASK, stalled);
    TEST_ASSERT_EQUAL_INT(3, app_core_sched_run(&core, 0u, 5000u));
    stalled = 0xFFFFFFFFu;
    TEST_ASSERT_EQUAL_INT(1, app_core_wdog_ready_and_reset(&core, &stalled));
    TEST_ASSERT_EQUAL_UINT32(0u, stalled);
    TEST_ASSERT_EQUAL_UINT32(0u, core.wdog.seen_mask);

    /* Only EVENTS_POLL and STORAGE_STEP run at 10 ms; METER stays stalled. */
    TEST_ASSERT_EQUAL_INT(2, app_core_sched_run(&core, 10000u, 5000u));
    stalled = 0u;
    TEST_ASSERT_EQUAL_INT(0, app_core_wdog_ready_and_reset(&core, &stalled));
    TEST_ASSERT_EQUAL_UINT32(APP_CORE_TASK_BIT(APP_CORE_TASK_METER_PERIODIC),
                             stalled);
    TEST_ASSERT_EQUAL_INT(3, app_core_sched_run(&core, 1000000u, 5000u));
    stalled = 0xFFFFFFFFu;
    TEST_ASSERT_EQUAL_INT(1, app_core_wdog_ready_and_reset(&core, &stalled));
    TEST_ASSERT_EQUAL_UINT32(0u, stalled);
}

static void test_diag_dump_has_handlers_and_queue(void)
{
    nd_app_core_t core;
    nd_store_queue_storage_t storage;
    nd_store_queue_config_t config = {
        .port = &fake_port,
        .depth = ND_STORE_QUEUE_MAX_DEPTH,
        .preerase_sectors = 0u,
        .erase_device_id = 0u,
        .sector_size = 0u,
        .sector_base = 0u,
    };
    uint8_t buffer[4] = {1u, 2u, 3u, 4u};
    char text[768];

    memset(&core, 0, sizeof(core));
    raw_counter = 0u;
    write_start_calls = 0;
    write_step_calls = 0;
    write_steps_to_finish = 2;
    step_ticks = 0u;
    app_core_init(&core);
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    TEST_ASSERT_NOT_NULL(queue);
    app_core_bind_store_queue(&core, queue);
    submit_write(queue, buffer);
    TEST_ASSERT_EQUAL_INT(3, app_core_sched_run(&core, 0u, 5000u));
    size_t written = app_core_diag_dump(&core, text, sizeof(text));
    TEST_ASSERT_TRUE(written > 0u);
    TEST_ASSERT_NOT_NULL(strstr(text, "queue[0] depth=8"));
    TEST_ASSERT_NOT_NULL(strstr(text, "handler[0] name=EVENTS_POLL"));
    TEST_ASSERT_NOT_NULL(strstr(text, "handler[1] name=STORAGE_STEP"));
    TEST_ASSERT_NOT_NULL(strstr(text, "handler[2] name=METER_PERIODIC"));
    TEST_ASSERT_NOT_NULL(strstr(text, "sched util_permille="));
    TEST_ASSERT_EQUAL_UINT32(0u, (uint32_t)app_core_diag_dump(NULL, text,
                                                               sizeof(text)));
}

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_scheduler_cycles_admits_and_accounts_tasks);
    RUN_TEST(test_urgent_event_drains_without_waiting_for_period);
    RUN_TEST(test_async_storage_completes_through_storage_step);
    RUN_TEST(test_finish_accounts_measured_overrun);
    RUN_TEST(test_watchdog_stalled_mask_and_recovery);
    RUN_TEST(test_diag_dump_has_handlers_and_queue);
    return UNITY_END();
}
