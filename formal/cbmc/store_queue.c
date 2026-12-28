/*
 * Bounded proof for the static store commit queue: ring indices stay inside
 * the configured depth, a full S0 queue backpressures without silently
 * dropping, high_watermark never exceeds depth, and same-key coalescing is
 * counted monotonically while the latest generation is delivered.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/storage/queue/nd_store_queue.c"

static int fake_write_start(void *ctx, uint8_t device_id, uint32_t offset,
                            const uint8_t *buf, uint16_t len, uint32_t now_us)
{
    (void)ctx;
    (void)device_id;
    (void)offset;
    (void)buf;
    (void)len;
    (void)now_us;
    return 0;
}

static int fake_write_step(void *ctx, uint32_t now_us)
{
    (void)ctx;
    (void)now_us;
    return 1;
}

static int fake_erase_start(void *ctx, uint8_t device_id, uint32_t offset,
                            uint32_t len, uint32_t now_us)
{
    (void)ctx;
    (void)device_id;
    (void)offset;
    (void)len;
    (void)now_us;
    return 0;
}

static int fake_erase_step(void *ctx, uint32_t now_us)
{
    (void)ctx;
    (void)now_us;
    return 1;
}

static const nd_store_queue_port_t port = {
    .ctx = NULL,
    .write_start = fake_write_start,
    .write_step = fake_write_step,
    .erase_start = fake_erase_start,
    .erase_step = fake_erase_step,
};

static uint8_t data[1] = {1u};

static nd_store_queue_request_t make_request(void)
{
    nd_store_queue_request_t request = {
        .device_id = 0u,
        .op = ND_STORE_OP_WRITE,
        .tier = ND_STORE_TIER_S0,
        .full_policy = ND_STORE_POLICY_DROP_NEW,
        .key_hash = 1u,
        .offset = 0u,
        .len = 1u,
        .caller_buf = data,
        .generation = 1u,
        .done_event_id = 1u,
    };
    return request;
}

static nd_store_queue_config_t make_config(uint8_t depth)
{
    nd_store_queue_config_t config = {
        .port = &port,
        .depth = depth,
        .preerase_sectors = 0u,
        .erase_device_id = 0u,
        .sector_size = 0u,
        .sector_base = 0u,
    };
    return config;
}

static void check_s0_full_no_loss(void)
{
    nd_store_queue_storage_t storage;
    nd_store_queue_config_t config = make_config(4u);
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    __CPROVER_assert(queue != NULL, "valid config initializes the queue");
    __CPROVER_assert(queue->stats.depth == 4u,
                     "stats depth matches the configured depth");

    nd_store_queue_request_t request = make_request();
    request.key_hash = 1u;
    __CPROVER_assert(nd_store_queue_submit(queue, &request) == ND_STORE_QUEUE_OK,
                     "first S0 submission fits");
    request.key_hash = 2u;
    __CPROVER_assert(nd_store_queue_submit(queue, &request) == ND_STORE_QUEUE_OK,
                     "second S0 submission fits");
    request.key_hash = 3u;
    __CPROVER_assert(nd_store_queue_submit(queue, &request) == ND_STORE_QUEUE_OK,
                     "third S0 submission fits");
    request.key_hash = 4u;
    __CPROVER_assert(nd_store_queue_submit(queue, &request) == ND_STORE_QUEUE_OK,
                     "fourth S0 submission fits");
    __CPROVER_assert(queue->stats.high_watermark == 4u,
                     "full queue watermark equals depth");
    __CPROVER_assert(queue->stats.dropped == 0u,
                     "accepted S0 requests are not dropped");

    uint32_t dropped_before = queue->stats.dropped;
    uint32_t busy_before = queue->stats.busy_rejects;
    request.key_hash = 99u;
    int result = nd_store_queue_submit(queue, &request);
    __CPROVER_assert(result == ND_ERR_BUSY,
                     "full S0 queue returns ND_ERR_BUSY");
    __CPROVER_assert(queue->stats.dropped == dropped_before,
                     "full S0 request does not silently drop");
    __CPROVER_assert(queue->stats.busy_rejects == busy_before + 1u,
                     "full S0 busy rejection is counted");
    __CPROVER_assert(queue->count <= queue->depth,
                     "ring count stays inside the configured depth");
    __CPROVER_assert(queue->head < queue->depth,
                     "ring head stays inside the configured depth");
    __CPROVER_assert(queue->stats.high_watermark <= queue->stats.depth,
                     "high watermark stays bounded after a busy reject");
}

static void check_ring_and_step_bounds(void)
{
    nd_store_queue_storage_t storage;
    nd_store_queue_config_t config = make_config(4u);
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    __CPROVER_assert(queue != NULL, "ring test initializes the queue");
    nd_store_queue_request_t request = make_request();
    request.tier = ND_STORE_TIER_S2;
    request.full_policy = ND_STORE_POLICY_COALESCE;
    request.done_event_id = 2u;
    for (uint8_t index = 0u; index < 4u; index++) {
        request.key_hash = (uint32_t)index + 10u;
        request.offset = (uint32_t)index;
        __CPROVER_assert(
            nd_store_queue_submit(queue, &request) == ND_STORE_QUEUE_OK,
            "unique requests enter the ring");
    }
    __CPROVER_assert(queue->head < queue->depth,
                     "head is in bounds after submit");
    __CPROVER_assert(queue->count == 4u,
                     "count holds the four queued requests");
    __CPROVER_assert(queue->stats.high_watermark <= queue->depth,
                     "watermark is in bounds after submit");
    for (uint8_t step = 0u; step < 8u; step++) {
        __CPROVER_assert(
            nd_store_queue_step(queue, (uint32_t)step * 1000u, 200u)
                == ND_STORE_QUEUE_OK,
            "step reports only valid status");
        __CPROVER_assert(queue->head < queue->depth,
                         "head is in bounds after step");
        __CPROVER_assert(queue->count <= queue->depth,
                         "count is in bounds after step");
        __CPROVER_assert(queue->stats.current <= queue->stats.depth,
                         "current depth is bounded after step");
        __CPROVER_assert(queue->stats.high_watermark <= queue->stats.depth,
                         "watermark is bounded after step");
    }
    __CPROVER_assert(queue->stats.completed == 4u,
                     "all queued requests complete within the bounded steps");
    __CPROVER_assert(queue->stats.dropped == 0u,
                     "normal draining drops nothing");
}

static void check_coalesce_generation(void)
{
    nd_store_queue_storage_t storage;
    nd_store_queue_config_t config = make_config(2u);
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    __CPROVER_assert(queue != NULL, "coalesce test initializes the queue");
    nd_store_queue_request_t request = make_request();
    request.tier = ND_STORE_TIER_S1;
    request.full_policy = ND_STORE_POLICY_COALESCE;
    request.key_hash = 42u;
    request.offset = 64u;
    request.done_event_id = 3u;
    __CPROVER_assert(nd_store_queue_submit(queue, &request) == ND_STORE_QUEUE_OK,
                     "first key enters the queue");
    uint32_t coalesced_before = queue->stats.coalesced;
    uint32_t current_before = queue->stats.current;
    request.generation = 2u;
    __CPROVER_assert(nd_store_queue_submit(queue, &request) == ND_STORE_QUEUE_OK,
                     "same key coalesces into the queued entry");
    __CPROVER_assert(queue->stats.coalesced == coalesced_before + 1u,
                     "coalesce count advances monotonically");
    __CPROVER_assert(queue->stats.current == current_before,
                     "coalescing does not grow the queue depth");
    __CPROVER_assert(queue->stats.high_watermark <= queue->stats.depth,
                     "coalescing keeps the watermark bounded");
    (void)nd_store_queue_step(queue, 0u, 200u);
    (void)nd_store_queue_step(queue, 1000u, 200u);
    uint8_t event = 0u;
    uint16_t generation = 0u;
    int status = -1;
    int polled = nd_store_queue_poll_done(queue, &event, &generation,
                                          &status);
    __CPROVER_assert(polled == 1, "coalesced request completes once");
    __CPROVER_assert(event == 3u, "completion carries the static event id");
    __CPROVER_assert(generation == 2u,
                     "completion carries the latest coalesced generation");
    __CPROVER_assert(status == ND_STORE_QUEUE_OK,
                     "coalesced completion reports success");
    __CPROVER_assert(nd_store_queue_poll_done(queue, &event, &generation,
                                              &status) == 0,
                     "a stale generation is not delivered twice");
}

int main(void)
{
    check_s0_full_no_loss();
    check_ring_and_step_bounds();
    check_coalesce_generation();
    return 0;
}
