#include "unity.h"

#include "domains/common/rtc_event.h"
#include "domains/common/spsc_ring.h"

static nd_spsc_storage_t ring_storage;
static nd_rtc_events_storage_t events_storage;

void setUp(void) {}
void tearDown(void) {}

static void test_ring_init_rejects_bad_capacity(void)
{
    TEST_ASSERT_NULL(nd_spsc_init(&ring_storage, 0u));
    TEST_ASSERT_NULL(nd_spsc_init(&ring_storage, 3u));
    TEST_ASSERT_NULL(nd_spsc_init(&ring_storage, ND_SPSC_CAPACITY_MAX * 2u));
    TEST_ASSERT_NULL(nd_spsc_init(NULL, 4u));
}

static void test_ring_fifo_order_and_bounds(void)
{
    nd_spsc_item_t item;
    nd_spsc_ring_t *ring = nd_spsc_init(&ring_storage, 4u);

    TEST_ASSERT_NOT_NULL(ring);
    TEST_ASSERT_EQUAL_UINT32(4u, nd_spsc_capacity(ring));
    TEST_ASSERT_TRUE(nd_spsc_empty(ring));
    TEST_ASSERT_EQUAL_UINT32(0u, nd_spsc_count(ring));
    TEST_ASSERT_EQUAL_INT(0, nd_spsc_pop(ring, &item));

    for (uint32_t index = 0u; index < 4u; index++) {
        item.type = index;
        item.data = index * 10u;
        TEST_ASSERT_EQUAL_INT(0, nd_spsc_push(ring, &item));
    }
    item.type = 99u;
    TEST_ASSERT_EQUAL_INT(-1, nd_spsc_push(ring, &item));
    TEST_ASSERT_EQUAL_UINT32(4u, nd_spsc_count(ring));

    for (uint32_t index = 0u; index < 4u; index++) {
        TEST_ASSERT_EQUAL_INT(1, nd_spsc_pop(ring, &item));
        TEST_ASSERT_EQUAL_UINT32(index, item.type);
        TEST_ASSERT_EQUAL_UINT32(index * 10u, item.data);
    }
    TEST_ASSERT_TRUE(nd_spsc_empty(ring));
    TEST_ASSERT_EQUAL_INT(0, nd_spsc_pop(ring, &item));
}

static void test_ring_wraps_between_producer_and_consumer(void)
{
    nd_spsc_item_t item;
    nd_spsc_ring_t *ring = nd_spsc_init(&ring_storage, 2u);

    TEST_ASSERT_NOT_NULL(ring);
    for (uint32_t round = 0u; round < 5u; round++) {
        item.type = round;
        item.data = round + 100u;
        TEST_ASSERT_EQUAL_INT(0, nd_spsc_push(ring, &item));
        TEST_ASSERT_EQUAL_INT(1, nd_spsc_pop(ring, &item));
        TEST_ASSERT_EQUAL_UINT32(round, item.type);
        TEST_ASSERT_EQUAL_UINT32(round + 100u, item.data);
    }
}

static void test_events_priority_tiers(void)
{
    nd_rtc_events_t *events =
        nd_rtc_events_init(&events_storage, ND_RTC_P0_CAPACITY,
                           ND_RTC_P1_CAPACITY, ND_RTC_P2_CAPACITY);
    nd_rtc_event_t event;

    TEST_ASSERT_NOT_NULL(events);
    TEST_ASSERT_TRUE(nd_rtc_events_empty(events));
    TEST_ASSERT_EQUAL_INT(0, nd_rtc_post(events, EVT_UI, 2u));
    TEST_ASSERT_EQUAL_INT(0, nd_rtc_post(events, EVT_LPTIM_TICK, 1u));
    TEST_ASSERT_EQUAL_INT(0, nd_rtc_post(events, EVT_BROWNOUT, 0u));
    TEST_ASSERT_EQUAL_UINT32(3u, nd_rtc_events_pending(events));

    TEST_ASSERT_EQUAL_INT(1, nd_rtc_fetch(events, &event));
    TEST_ASSERT_EQUAL_UINT32(EVT_BROWNOUT, event.type);
    TEST_ASSERT_EQUAL_UINT32(0u, event.data);
    TEST_ASSERT_EQUAL_INT(1, nd_rtc_fetch(events, &event));
    TEST_ASSERT_EQUAL_UINT32(EVT_LPTIM_TICK, event.type);
    TEST_ASSERT_EQUAL_INT(1, nd_rtc_fetch(events, &event));
    TEST_ASSERT_EQUAL_UINT32(EVT_UI, event.type);
    TEST_ASSERT_EQUAL_INT(0, nd_rtc_fetch(events, &event));
    TEST_ASSERT_TRUE(nd_rtc_events_empty(events));
}

static void test_events_reject_unknown_and_full_tier(void)
{
    nd_rtc_events_t *events =
        nd_rtc_events_init(&events_storage, 2u, 2u, 2u);

    TEST_ASSERT_NOT_NULL(events);
    TEST_ASSERT_EQUAL_INT(-2, nd_rtc_post(events, EVT_TYPE_COUNT, 0u));
    for (uint32_t index = 0u; index < 2u; index++) {
        TEST_ASSERT_EQUAL_INT(0, nd_rtc_post(events, EVT_CSS, index));
    }
    TEST_ASSERT_EQUAL_INT(-1, nd_rtc_post(events, EVT_CSS, 3u));
    TEST_ASSERT_EQUAL_INT(0, nd_rtc_post(events, EVT_RX_FRAME, 4u));
}

static int record_handler(const nd_rtc_event_t *event, void *ctx)
{
    uint32_t *calls = ctx;

    (*calls)++;
    return event->type == EVT_CLOCK_FAULT ? -1 : 0;
}

static void test_poll_once_drains_one_event(void)
{
    nd_rtc_events_t *events =
        nd_rtc_events_init(&events_storage, 2u, 2u, 2u);
    uint32_t calls = 0u;

    TEST_ASSERT_NOT_NULL(events);
    TEST_ASSERT_EQUAL_INT(0, nd_rtc_poll_once(events, record_handler, &calls));
    TEST_ASSERT_EQUAL_INT(0, nd_rtc_post(events, EVT_PULSE, 7u));
    TEST_ASSERT_EQUAL_INT(0, nd_rtc_post(events, EVT_RX_FRAME, 8u));
    TEST_ASSERT_EQUAL_INT(1, nd_rtc_poll_once(events, record_handler, &calls));
    TEST_ASSERT_EQUAL_UINT32(1u, calls);
    TEST_ASSERT_EQUAL_UINT32(1u, nd_rtc_events_pending(events));
    TEST_ASSERT_EQUAL_INT(0, nd_rtc_post(events, EVT_CLOCK_FAULT, 0u));
    TEST_ASSERT_EQUAL_INT(-1, nd_rtc_poll_once(events, record_handler, &calls));
    TEST_ASSERT_EQUAL_UINT32(2u, calls);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_ring_init_rejects_bad_capacity);
    RUN_TEST(test_ring_fifo_order_and_bounds);
    RUN_TEST(test_ring_wraps_between_producer_and_consumer);
    RUN_TEST(test_events_priority_tiers);
    RUN_TEST(test_events_reject_unknown_and_full_tier);
    RUN_TEST(test_poll_once_drains_one_event);
    return UNITY_END();
}
