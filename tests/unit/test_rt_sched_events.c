#include "unity.h"

#include <stdint.h>
#include <string.h>

#include "components/core/rt_sched/nd_rt_sched.h"
#include "components/core/rt_events/nd_rt_events.h"

static const nd_rt_task_desc_t one_task[] = {
    {
        .name = "periodic",
        .period_us = 1000u,
        .deadline_us = 500u,
        .declared_max_us = 100u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
};

static const nd_rt_task_desc_t aging_tasks[] = {
    {
        .name = "high",
        .period_us = 1000u,
        .deadline_us = 500u,
        .declared_max_us = 10u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
    {
        .name = "low",
        .period_us = 1000u,
        .deadline_us = 500u,
        .declared_max_us = 10u,
        .base_priority = 1u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
};

static const nd_rt_task_desc_t overbudget_tasks[] = {
    {
        .name = "over",
        .period_us = 1000u,
        .deadline_us = 1000u,
        .declared_max_us = 100u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
};

static const nd_rt_task_desc_t util_over[] = {
    {
        .name = "a",
        .period_us = 1000u,
        .deadline_us = 1000u,
        .declared_max_us = 400u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
    {
        .name = "b",
        .period_us = 1000u,
        .deadline_us = 1000u,
        .declared_max_us = 400u,
        .base_priority = 1u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
};

static const nd_rt_task_desc_t defer_task[] = {
    {
        .name = "defer",
        .period_us = 1000u,
        .deadline_us = 1000u,
        .declared_max_us = 100u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_DEFER,
    },
};

static const nd_rt_task_desc_t wrap_task[] = {
    {
        .name = "wrap",
        .period_us = 0x80000000u,
        .deadline_us = 100u,
        .declared_max_us = 10u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
};

static const nd_rt_task_desc_t util_edge[] = {
    {
        .name = "c",
        .period_us = 1000u,
        .deadline_us = 1000u,
        .declared_max_us = 350u,
        .base_priority = 0u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
    {
        .name = "d",
        .period_us = 1000u,
        .deadline_us = 1000u,
        .declared_max_us = 350u,
        .base_priority = 1u,
        .overbudget_policy = ND_RT_OVERBUDGET_POLICY_WARN,
    },
};

static void test_full_backpressure_policies_and_margin(void)
{
    nd_evt_stream_t stream;
    TEST_ASSERT_EQUAL_INT(-1, nd_evt_stream_init(&stream, 0u,
                                                 ND_EVT_DROP_NEW));
    TEST_ASSERT_EQUAL_INT(0, nd_evt_stream_init(&stream, 4u,
                                                ND_EVT_DROP_NEW));
    for (uint32_t value = 1u; value <= 4u; value++) {
        TEST_ASSERT_EQUAL_INT(1, nd_evt_stream_push(&stream, value));
    }
    TEST_ASSERT_EQUAL_UINT32(4u, stream.current);
    TEST_ASSERT_EQUAL_UINT32(4u, stream.high_watermark);
    TEST_ASSERT_EQUAL_INT(0, nd_evt_stream_push(&stream, 5u));
    TEST_ASSERT_EQUAL_UINT32(1u, stream.dropped);
    TEST_ASSERT_EQUAL_UINT32(5u, stream.rx);
    uint32_t sample = 0u;
    for (uint32_t value = 1u; value <= 4u; value++) {
        TEST_ASSERT_EQUAL_INT(1, nd_evt_stream_pop(&stream, &sample));
        TEST_ASSERT_EQUAL_UINT32(value, sample);
    }
    TEST_ASSERT_EQUAL_INT(0, nd_evt_stream_pop(&stream, &sample));

    TEST_ASSERT_EQUAL_INT(0, nd_evt_stream_init(&stream, 2u,
                                                ND_EVT_DROP_OLD));
    TEST_ASSERT_EQUAL_INT(1, nd_evt_stream_push(&stream, 10u));
    TEST_ASSERT_EQUAL_INT(1, nd_evt_stream_push(&stream, 20u));
    TEST_ASSERT_EQUAL_INT(1, nd_evt_stream_push(&stream, 30u));
    TEST_ASSERT_EQUAL_UINT32(1u, stream.dropped);
    TEST_ASSERT_EQUAL_UINT32(2u, stream.high_watermark);
    TEST_ASSERT_EQUAL_INT(1, nd_evt_stream_pop(&stream, &sample));
    TEST_ASSERT_EQUAL_UINT32(20u, sample);
    TEST_ASSERT_EQUAL_INT(1, nd_evt_stream_pop(&stream, &sample));
    TEST_ASSERT_EQUAL_UINT32(30u, sample);

    nd_evt_cmd_queue_t queue;
    TEST_ASSERT_EQUAL_INT(-1, nd_evt_cmd_queue_init(&queue, 0u,
                                                     ND_EVT_DROP_NEW));
    TEST_ASSERT_EQUAL_INT(0, nd_evt_cmd_queue_init(&queue, 3u,
                                                   ND_EVT_DROP_NEW));
    TEST_ASSERT_EQUAL_UINT32(3u, (uint32_t)nd_evt_cmd_queue_margin(&queue));
    TEST_ASSERT_EQUAL_INT(1, nd_evt_cmd_queue_push(&queue, 100u));
    TEST_ASSERT_EQUAL_INT(1, nd_evt_cmd_queue_push(&queue, 200u));
    TEST_ASSERT_EQUAL_UINT32(1u, (uint32_t)nd_evt_cmd_queue_margin(&queue));
    TEST_ASSERT_EQUAL_INT(1, nd_evt_cmd_queue_push(&queue, 300u));
    TEST_ASSERT_EQUAL_UINT32(0u, (uint32_t)nd_evt_cmd_queue_margin(&queue));
    TEST_ASSERT_EQUAL_INT(0, nd_evt_cmd_queue_push(&queue, 400u));
    TEST_ASSERT_EQUAL_UINT32(1u, queue.dropped);
    TEST_ASSERT_EQUAL_UINT32(3u, queue.high_watermark);
    uint32_t command = 0u;
    TEST_ASSERT_EQUAL_INT(1, nd_evt_cmd_queue_pop(&queue, &command));
    TEST_ASSERT_EQUAL_UINT32(100u, command);

    TEST_ASSERT_EQUAL_INT(0, nd_evt_cmd_queue_init(&queue, 2u,
                                                   ND_EVT_DROP_OLD));
    TEST_ASSERT_EQUAL_INT(1, nd_evt_cmd_queue_push(&queue, 1u));
    TEST_ASSERT_EQUAL_INT(1, nd_evt_cmd_queue_push(&queue, 2u));
    TEST_ASSERT_EQUAL_INT(1, nd_evt_cmd_queue_push(&queue, 3u));
    TEST_ASSERT_EQUAL_UINT32(1u, queue.dropped);
    TEST_ASSERT_EQUAL_UINT32(2u, queue.high_watermark);
    TEST_ASSERT_EQUAL_INT(1, nd_evt_cmd_queue_pop(&queue, &command));
    TEST_ASSERT_EQUAL_UINT32(2u, command);
    TEST_ASSERT_EQUAL_INT(1, nd_evt_cmd_queue_pop(&queue, &command));
    TEST_ASSERT_EQUAL_UINT32(3u, command);
}

static void test_completion_timeout_same_tick_deterministic(void)
{
    uint32_t stale = 0u;
    TEST_ASSERT_EQUAL_INT(0, nd_evt_completion_match(7u, 6u, &stale));
    TEST_ASSERT_EQUAL_UINT32(1u, stale);
    TEST_ASSERT_EQUAL_INT(1, nd_evt_completion_match(7u, 7u, &stale));
    TEST_ASSERT_EQUAL_UINT32(1u, stale);
    TEST_ASSERT_EQUAL_INT(0, nd_evt_completion_match(7u, 8u, NULL));

    nd_rt_sched_storage_t storage;
    nd_rt_sched_t *sched = nd_rt_sched_init(&storage, one_task, 1u, 0u);
    TEST_ASSERT_NOT_NULL(sched);
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_next(sched, 0u, 200u));
    /* Exactly on due + deadline is still on time; one tick later slips. */
    nd_rt_sched_finish(sched, 0, 500u, 20u);
    nd_rt_sched_task_stats_t stats;
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(sched, 0u, &stats));
    TEST_ASSERT_EQUAL_UINT32(0u, stats.slip);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.invocations);

    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_next(sched, 1000u, 200u));
    nd_rt_sched_finish(sched, 0, 1000u + 500u + 1u, 20u);
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(sched, 0u, &stats));
    TEST_ASSERT_EQUAL_UINT32(1u, stats.slip);
}

static void test_cancel_late_completion_generation_rejected(void)
{
    nd_evt_completion_t completion;
    nd_evt_completion_init(&completion, 3u);
    TEST_ASSERT_EQUAL_UINT32(4u, nd_evt_completion_cancel(&completion));
    TEST_ASSERT_EQUAL_UINT32(4u, completion.generation);
    TEST_ASSERT_EQUAL_INT(0, nd_evt_completion_complete(&completion, 3u));
    TEST_ASSERT_EQUAL_UINT32(1u, completion.stale_count);
    TEST_ASSERT_EQUAL_UINT32(0u, completion.accepted_count);
    TEST_ASSERT_EQUAL_INT(1, nd_evt_completion_complete(&completion, 4u));
    TEST_ASSERT_EQUAL_UINT32(1u, completion.stale_count);
    TEST_ASSERT_EQUAL_UINT32(1u, completion.accepted_count);
}

static void test_consumer_absence_watermark_slip_aging_no_starvation(void)
{
    nd_evt_cmd_queue_t queue;
    TEST_ASSERT_EQUAL_INT(0, nd_evt_cmd_queue_init(&queue, 4u,
                                                   ND_EVT_DROP_OLD));
    for (uint32_t value = 0u; value < 6u; value++) {
        (void)nd_evt_cmd_queue_push(&queue, value);
    }
    TEST_ASSERT_EQUAL_UINT32(4u, queue.high_watermark);
    TEST_ASSERT_EQUAL_UINT32(2u, queue.dropped);

    nd_rt_sched_storage_t storage;
    nd_rt_sched_t *sched = nd_rt_sched_init(&storage, aging_tasks, 2u, 5u);
    TEST_ASSERT_NOT_NULL(sched);
    int chosen = ND_RT_SCHED_NONE;
    int saw_low = 0;
    for (uint32_t call = 0u; call < 10u; call++) {
        uint32_t now = call * 1000u;
        chosen = nd_rt_sched_next(sched, now, 100u);
        TEST_ASSERT_TRUE(chosen == 0 || chosen == 1);
        nd_rt_sched_finish(sched, chosen, now, 3u);
        if (chosen == 1) {
            saw_low = 1;
            break;
        }
    }
    TEST_ASSERT_TRUE(saw_low);
    nd_rt_sched_task_stats_t low;
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(sched, 1u, &low));
    TEST_ASSERT_EQUAL_UINT32(1u, low.slip);
    TEST_ASSERT_EQUAL_UINT32(0u, low.age);
    TEST_ASSERT_EQUAL_UINT32(1u, low.invocations);
}

static void test_burst_latest_coalesce_edge_saturation(void)
{
    nd_evt_latest_t latest;
    nd_evt_latest_init(&latest);
    nd_evt_latest_publish(&latest, 1u);
    nd_evt_latest_publish(&latest, 2u);
    nd_evt_latest_publish(&latest, 3u);
    TEST_ASSERT_EQUAL_UINT32(2u, latest.coalesced);
    uint32_t value = 0u;
    TEST_ASSERT_EQUAL_INT(1, nd_evt_latest_consume(&latest, &value));
    TEST_ASSERT_EQUAL_UINT32(3u, value);
    TEST_ASSERT_EQUAL_INT(0, nd_evt_latest_consume(&latest, &value));
    TEST_ASSERT_EQUAL_UINT32(2u, latest.coalesced);

    nd_evt_edge_t edge;
    nd_evt_edge_init(&edge);
    nd_evt_edge_raise(&edge, UINT32_MAX - 5u);
    nd_evt_edge_raise(&edge, 10u);
    TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, nd_evt_edge_take(&edge));
    TEST_ASSERT_EQUAL_UINT32(0u, nd_evt_edge_take(&edge));
    nd_evt_edge_raise(&edge, 4u);
    TEST_ASSERT_EQUAL_UINT32(4u, nd_evt_edge_take(&edge));
}

static void test_progress_watchdog_stall_dump_and_truncation(void)
{
    nd_progress_wdog_t wdog;
    uint32_t stalled = 0u;
    nd_progress_wdog_init(&wdog, 0x5u);
    nd_progress_wdog_heartbeat(&wdog, 0x2u);
    TEST_ASSERT_EQUAL_INT(0, nd_progress_wdog_ready_and_reset(&wdog,
                                                               &stalled));
    TEST_ASSERT_EQUAL_UINT32(0x5u, stalled);
    nd_progress_wdog_heartbeat(&wdog, 0x1u);
    TEST_ASSERT_EQUAL_INT(0, nd_progress_wdog_ready_and_reset(&wdog,
                                                               &stalled));
    TEST_ASSERT_EQUAL_UINT32(0x4u, stalled);
    nd_progress_wdog_heartbeat(&wdog, 0x4u);
    TEST_ASSERT_EQUAL_INT(1, nd_progress_wdog_ready_and_reset(&wdog,
                                                               &stalled));
    TEST_ASSERT_EQUAL_UINT32(0u, stalled);
    TEST_ASSERT_EQUAL_INT(0, nd_progress_wdog_ready_and_reset(&wdog,
                                                               &stalled));
    TEST_ASSERT_EQUAL_UINT32(0x5u, stalled);

    nd_progress_wdog_t zero_wdog;
    uint32_t zero_stalled = 0xFFFFFFFFu;
    nd_progress_wdog_init(&zero_wdog, 0u);
    TEST_ASSERT_EQUAL_INT(0, nd_progress_wdog_ready_and_reset(&zero_wdog,
                                                               &zero_stalled));
    TEST_ASSERT_EQUAL_UINT32(0u, zero_stalled);
    nd_progress_wdog_heartbeat(&zero_wdog, 0xFFFFFFFFu);
    TEST_ASSERT_EQUAL_INT(0, nd_progress_wdog_ready_and_reset(&zero_wdog,
                                                               &zero_stalled));

    nd_rt_sched_storage_t storage;
    nd_rt_sched_t *sched = nd_rt_sched_init(&storage, one_task, 1u, 5u);
    TEST_ASSERT_NOT_NULL(sched);
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_next(sched, 0u, 200u));
    nd_rt_sched_finish(sched, 0, 25u, 25u);
    nd_rt_queue_diag_t diag[2];
    diag[0].depth = 4u;
    diag[0].current = 2u;
    diag[0].high_watermark = 3u;
    diag[0].rx = 9u;
    diag[0].dropped = 1u;
    diag[0].coalesced = 2u;
    diag[1] = diag[0];
    char text[512];
    size_t written = nd_rt_diag_dump(text, sizeof(text), diag, 2u, sched);
    TEST_ASSERT_TRUE(written > 0u);
    TEST_ASSERT_EQUAL_UINT32((uint32_t)written, (uint32_t)strlen(text));
    TEST_ASSERT_NOT_NULL(strstr(text, "queue[0] depth=4 current=2 "
                                     "high_watermark=3 rx=9 dropped=1 "
                                     "coalesced=2"));
    TEST_ASSERT_NOT_NULL(strstr(text, "handler[0] name=periodic "
                                     "invocations=1 max_us=25 total_us=25 "
                                     "overrun=0 slip=0 util_permille=100"));

    struct {
        char small[16];
        uint8_t guard[8];
    } truncated;
    memset(&truncated, 0xa5, sizeof(truncated));
    size_t small_written = nd_rt_diag_dump(truncated.small,
                                           sizeof(truncated.small),
                                           diag, 2u, sched);
    TEST_ASSERT_TRUE(small_written <= sizeof(truncated.small) - 1u);
    TEST_ASSERT_EQUAL_UINT32((uint32_t)small_written,
                             (uint32_t)strlen(truncated.small));
    for (size_t i = 0u; i < sizeof(truncated.guard); i++) {
        TEST_ASSERT_EQUAL_UINT8(0xa5u, truncated.guard[i]);
    }
    TEST_ASSERT_EQUAL_UINT32(0u, (uint32_t)nd_rt_diag_dump(NULL, 0u,
                                                           diag, 2u, sched));
}

static void test_utilization_warn_and_budget_admission_reject(void)
{
    nd_rt_sched_storage_t storage;
    nd_rt_sched_t *sched = nd_rt_sched_init(&storage, util_over, 2u, 0u);
    TEST_ASSERT_NOT_NULL(sched);
    TEST_ASSERT_EQUAL_UINT32(800u, nd_rt_sched_utilization_permille(sched));
    TEST_ASSERT_TRUE((nd_rt_sched_flags(sched) & ND_RT_UTIL_WARN) != 0u);

    nd_rt_sched_storage_t edge_storage;
    nd_rt_sched_t *edge = nd_rt_sched_init(&edge_storage, util_edge, 2u, 0u);
    TEST_ASSERT_NOT_NULL(edge);
    TEST_ASSERT_EQUAL_UINT32(700u, nd_rt_sched_utilization_permille(edge));
    TEST_ASSERT_EQUAL_UINT32(0u, nd_rt_sched_flags(edge) & ND_RT_UTIL_WARN);

    nd_rt_sched_storage_t over_storage;
    nd_rt_sched_t *over = nd_rt_sched_init(&over_storage, overbudget_tasks,
                                           1u, 10u);
    TEST_ASSERT_NOT_NULL(over);
    TEST_ASSERT_EQUAL_INT(ND_RT_SCHED_NONE,
                          nd_rt_sched_next(over, 0u, 109u));
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_next(over, 0u, 110u));
    nd_rt_sched_finish(over, 0, 150u, 150u);
    nd_rt_sched_task_stats_t stats;
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(over, 0u, &stats));
    TEST_ASSERT_EQUAL_UINT32(1u, stats.overrun);
    TEST_ASSERT_EQUAL_UINT32(150u, stats.max_us);
    TEST_ASSERT_TRUE((nd_rt_sched_flags(over) & ND_RT_OVERBUDGET_WARN) != 0u);
    TEST_ASSERT_EQUAL_UINT32(150u,
                             nd_rt_sched_measured_utilization_permille(over));
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_next(over, 1000u, 200u));
    nd_rt_sched_finish(over, 0, 1032u, 32u);
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(over, 0u, &stats));
    TEST_ASSERT_EQUAL_UINT32(141u, stats.max_us);
    TEST_ASSERT_EQUAL_UINT32(150u, stats.peak_us);
}

void setUp(void) {}
void tearDown(void) {}

static void test_wrap_boundary_and_inflight_no_reentry(void)
{
    nd_rt_sched_storage_t storage;
    nd_rt_sched_t *sched = nd_rt_sched_init(&storage, wrap_task, 1u, 0u);
    TEST_ASSERT_NOT_NULL(sched);
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_next(sched, 0u, 100u));
    TEST_ASSERT_EQUAL_INT(ND_RT_SCHED_NONE,
                          nd_rt_sched_next(sched, 0u, 100u));
    nd_rt_sched_finish(sched, 0, 0u, 5u);
    TEST_ASSERT_EQUAL_INT(ND_RT_SCHED_NONE,
                          nd_rt_sched_next(sched, 0x7FFFFFFFu, 100u));
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_next(sched, 0x80000000u, 100u));
    nd_rt_sched_finish(sched, 0, 0x80000000u, 5u);
    /* due = 0x80000000 + 0x80000000 wraps to 0, never pinned at UINT32_MAX. */
    TEST_ASSERT_EQUAL_INT(ND_RT_SCHED_NONE,
                          nd_rt_sched_next(sched, 0xFFFFFFFFu, 100u));
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_next(sched, 0u, 100u));
    nd_rt_sched_task_stats_t stats;
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_task_stats(sched, 0u, &stats));
    TEST_ASSERT_EQUAL_UINT32(2u, stats.invocations);
}

static void test_defer_policy_uses_measured_cost(void)
{
    nd_rt_sched_storage_t storage;
    nd_rt_sched_t *sched = nd_rt_sched_init(&storage, defer_task, 1u, 10u);
    TEST_ASSERT_NOT_NULL(sched);
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_next(sched, 0u, 110u));
    nd_rt_sched_finish(sched, 0, 50u, 150u);
    /* measured_max_us=150 > declared 100: cost becomes 150 + guard 10. */
    TEST_ASSERT_EQUAL_INT(ND_RT_SCHED_NONE,
                          nd_rt_sched_next(sched, 1000u, 159u));
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_next(sched, 1000u, 160u));
    nd_rt_sched_finish(sched, 0, 1000u, 150u);
    TEST_ASSERT_EQUAL_INT(0, nd_rt_sched_next(sched, 2000u, 160u));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_full_backpressure_policies_and_margin);
    RUN_TEST(test_completion_timeout_same_tick_deterministic);
    RUN_TEST(test_cancel_late_completion_generation_rejected);
    RUN_TEST(test_consumer_absence_watermark_slip_aging_no_starvation);
    RUN_TEST(test_burst_latest_coalesce_edge_saturation);
    RUN_TEST(test_progress_watchdog_stall_dump_and_truncation);
    RUN_TEST(test_utilization_warn_and_budget_admission_reject);
    RUN_TEST(test_wrap_boundary_and_inflight_no_reentry);
    RUN_TEST(test_defer_policy_uses_measured_cost);
    return UNITY_END();
}
