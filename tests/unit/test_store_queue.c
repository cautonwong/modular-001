#include "unity.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "components/storage/queue/nd_store_queue.h"
#include "tests/sim/store_timing_model.h"

#define TEST_DEPTH 8u

typedef struct {
    nd_store_queue_port_t port;
    uint32_t write_delay_us;
    uint32_t erase_delay_us;
    uint32_t write_until_us;
    uint32_t erase_until_us;
    const uint8_t *write_buf;
    uint32_t write_offset;
    uint16_t write_len;
    uint32_t erase_offset;
    uint32_t erase_len;
    uint8_t active_kind; /* 1 write, 2 erase */
    uint32_t writes_started;
    uint32_t writes_finished;
    uint32_t erases_started;
    uint32_t erases_finished;
    uint32_t last_write_offset[8];
    uint16_t last_write_len[8];
    uint8_t written_bytes[8][32];
} fake_port_t;

static int fake_write_start(void *ctx, uint8_t device_id, uint32_t offset,
                            const uint8_t *buf, uint16_t len, uint32_t now_us)
{
    fake_port_t *port = ctx;
    (void)device_id;
    if (port == NULL || buf == NULL || len == 0u
        || port->active_kind != 0u) {
        return -1;
    }
    port->active_kind = 1u;
    port->write_buf = buf;
    port->write_offset = offset;
    port->write_len = len;
    port->write_until_us = now_us + port->write_delay_us;
    uint32_t slot = port->writes_started;
    if (slot < 8u) {
        port->last_write_offset[slot] = offset;
        port->last_write_len[slot] = len;
        uint16_t copy = len > sizeof(port->written_bytes[0])
                            ? (uint16_t)sizeof(port->written_bytes[0])
                            : len;
        memcpy(port->written_bytes[slot], buf, copy);
    }
    port->writes_started++;
    return 0;
}

static int fake_write_step(void *ctx, uint32_t now_us)
{
    fake_port_t *port = ctx;
    if (port == NULL || port->active_kind != 1u) {
        return -1;
    }
    if (now_us < port->write_until_us) {
        return 0;
    }
    port->active_kind = 0u;
    port->writes_finished++;
    return 1;
}

static int fake_erase_start(void *ctx, uint8_t device_id, uint32_t offset,
                            uint32_t len, uint32_t now_us)
{
    fake_port_t *port = ctx;
    (void)device_id;
    if (port == NULL || len == 0u || port->active_kind != 0u) {
        return -1;
    }
    port->active_kind = 2u;
    port->erase_offset = offset;
    port->erase_len = len;
    port->erase_until_us = now_us + port->erase_delay_us;
    port->erases_started++;
    return 0;
}

static int fake_erase_step(void *ctx, uint32_t now_us)
{
    fake_port_t *port = ctx;
    if (port == NULL || port->active_kind != 2u) {
        return -1;
    }
    if (now_us < port->erase_until_us) {
        return 0;
    }
    port->active_kind = 0u;
    port->erases_finished++;
    return 1;
}

static void fake_port_init(fake_port_t *port)
{
    memset(port, 0, sizeof(*port));
    port->write_delay_us = 1000u;
    port->erase_delay_us = 1000u;
    port->port.ctx = port;
    port->port.write_start = fake_write_start;
    port->port.write_step = fake_write_step;
    port->port.erase_start = fake_erase_start;
    port->port.erase_step = fake_erase_step;
}

static nd_store_queue_config_t queue_config(const fake_port_t *port,
                                            uint8_t depth)
{
    return (nd_store_queue_config_t){
        .port = &port->port,
        .depth = depth,
        .preerase_sectors = 0u,
        .erase_device_id = SIM_STORE_DEVICE_NOR,
        .sector_size = 0u,
        .sector_base = 0u,
    };
}

static nd_store_queue_request_t make_write(uint8_t *buf, uint32_t key,
                                           uint32_t offset, uint16_t len,
                                           uint16_t generation,
                                           uint8_t event_id)
{
    return (nd_store_queue_request_t){
        .device_id = SIM_STORE_DEVICE_EEPROM,
        .op = ND_STORE_OP_WRITE,
        .tier = ND_STORE_TIER_S1,
        .full_policy = ND_STORE_POLICY_COALESCE,
        .key_hash = key,
        .offset = offset,
        .len = len,
        .caller_buf = buf,
        .generation = generation,
        .done_event_id = event_id,
    };
}

static void run_until_empty(nd_store_queue_t *queue, uint32_t *now_us,
                            uint32_t budget_us)
{
    for (uint32_t step = 0; step < 2000u; step++) {
        if (nd_store_queue_empty(queue)) {
            return;
        }
        TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                              nd_store_queue_step(queue, *now_us, budget_us));
        *now_us += 1000u;
    }
    TEST_FAIL_MESSAGE("queue did not drain within the bounded loop");
}

static void test_s0_full_queue_backpressures_without_dropping(void)
{
    fake_port_t port;
    nd_store_queue_storage_t storage;
    fake_port_init(&port);
    nd_store_queue_config_t config = queue_config(&port, 2u);
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    uint8_t a[8] = {1};
    uint8_t b[8] = {2};
    uint8_t c[8] = {3};
    nd_store_queue_request_t first = make_write(a, 1u, 0u, 8u, 1u, 1u);
    nd_store_queue_request_t second = make_write(b, 2u, 16u, 8u, 2u, 2u);
    nd_store_queue_request_t third = make_write(c, 3u, 32u, 8u, 3u, 3u);

    first.tier = ND_STORE_TIER_S0;
    first.full_policy = ND_STORE_POLICY_DROP_NEW;
    second.tier = ND_STORE_TIER_S0;
    second.full_policy = ND_STORE_POLICY_DROP_NEW;
    third.tier = ND_STORE_TIER_S0;
    third.full_policy = ND_STORE_POLICY_DROP_NEW;
    TEST_ASSERT_NOT_NULL(queue);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &first));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &second));
    TEST_ASSERT_EQUAL_INT(ND_ERR_BUSY, nd_store_queue_submit(queue, &third));

    nd_store_queue_stats_t stats;
    nd_store_queue_stats(queue, &stats);
    TEST_ASSERT_EQUAL_UINT32(2u, stats.depth);
    TEST_ASSERT_EQUAL_UINT32(2u, stats.current);
    TEST_ASSERT_EQUAL_UINT32(2u, stats.high_watermark);
    TEST_ASSERT_EQUAL_UINT32(0u, stats.dropped);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.busy_rejects);
    TEST_ASSERT_EQUAL_UINT32(3u, stats.rx_total);

    uint32_t now = 0u;
    run_until_empty(queue, &now, 200u);
    TEST_ASSERT_EQUAL_UINT32(2u, port.writes_started);
    nd_store_queue_stats(queue, &stats);
    TEST_ASSERT_EQUAL_UINT32(0u, stats.dropped);
    int completions = 0;
    uint8_t event_id = 0u;
    uint16_t generation = 0u;
    int status = 0;
    while (nd_store_queue_poll_done(queue, &event_id, &generation,
                                    &status) != 0) {
        completions++;
    }
    TEST_ASSERT_EQUAL_INT(2, completions);
    TEST_ASSERT_EQUAL_UINT32(0u, nd_store_queue_done_events(queue));
}

static void test_s2_drop_old_counts_and_discards_oldest(void)
{
    fake_port_t port;
    nd_store_queue_storage_t storage;
    fake_port_init(&port);
    nd_store_queue_config_t config = queue_config(&port, 2u);
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    uint8_t a[8] = {1};
    uint8_t b[8] = {2};
    uint8_t c[8] = {3};
    nd_store_queue_request_t first = make_write(a, 10u, 0u, 8u, 1u, 0u);
    nd_store_queue_request_t second = make_write(b, 11u, 8u, 8u, 2u, 0u);
    nd_store_queue_request_t third = make_write(c, 12u, 16u, 8u, 3u, 0u);

    first.tier = ND_STORE_TIER_S2;
    first.full_policy = ND_STORE_POLICY_DROP_OLD;
    second.tier = ND_STORE_TIER_S2;
    second.full_policy = ND_STORE_POLICY_DROP_OLD;
    third.tier = ND_STORE_TIER_S2;
    third.full_policy = ND_STORE_POLICY_DROP_OLD;
    TEST_ASSERT_NOT_NULL(queue);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &first));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &second));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &third));

    nd_store_queue_stats_t stats;
    nd_store_queue_stats(queue, &stats);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.dropped);
    TEST_ASSERT_EQUAL_UINT32(2u, stats.current);
    TEST_ASSERT_EQUAL_UINT32(2u, stats.high_watermark);

    uint32_t now = 0u;
    run_until_empty(queue, &now, 200u);
    TEST_ASSERT_EQUAL_UINT32(2u, port.writes_started);
    TEST_ASSERT_EQUAL_UINT32(8u, port.last_write_offset[0]);
    TEST_ASSERT_EQUAL_UINT32(16u, port.last_write_offset[1]);
}

static void test_same_key_coalesces_and_updates_generation(void)
{
    fake_port_t port;
    nd_store_queue_storage_t storage;
    fake_port_init(&port);
    nd_store_queue_config_t config = queue_config(&port, 4u);
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    uint8_t a[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    uint8_t b[8] = {8, 7, 6, 5, 4, 3, 2, 1};
    nd_store_queue_request_t first = make_write(a, 77u, 128u, 8u, 1u, 4u);
    nd_store_queue_request_t second = make_write(b, 77u, 128u, 8u, 2u, 4u);

    TEST_ASSERT_NOT_NULL(queue);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &first));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &second));

    nd_store_queue_stats_t stats;
    nd_store_queue_stats(queue, &stats);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.current);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.high_watermark);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.coalesced);

    uint32_t now = 0u;
    run_until_empty(queue, &now, 200u);
    TEST_ASSERT_EQUAL_UINT32(1u, port.writes_started);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(b, port.written_bytes[0], 8u);

    uint8_t event_id = 0u;
    uint16_t generation = 0u;
    int status = -99;
    TEST_ASSERT_EQUAL_INT(1, nd_store_queue_poll_done(
                                 queue, &event_id, &generation, &status));
    TEST_ASSERT_EQUAL_UINT8(4u, event_id);
    TEST_ASSERT_EQUAL_UINT16(2u, generation);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, status);
    TEST_ASSERT_EQUAL_INT(0, nd_store_queue_poll_done(
                                 queue, &event_id, &generation, &status));
}

static void test_change_detection_skips_unchanged_write(void)
{
    fake_port_t port;
    nd_store_queue_storage_t storage;
    fake_port_init(&port);
    nd_store_queue_config_t config = queue_config(&port, 4u);
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    uint8_t a[8] = {9, 8, 7, 6, 5, 4, 3, 2};
    uint8_t b[8] = {1, 1, 1, 1, 1, 1, 1, 1};
    nd_store_queue_request_t first = make_write(a, 55u, 256u, 8u, 1u, 5u);
    nd_store_queue_request_t same = make_write(a, 55u, 256u, 8u, 2u, 5u);
    nd_store_queue_request_t changed = make_write(b, 55u, 256u, 8u, 3u, 5u);
    uint32_t now = 0u;

    TEST_ASSERT_NOT_NULL(queue);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &first));
    run_until_empty(queue, &now, 200u);
    TEST_ASSERT_EQUAL_UINT32(1u, port.writes_started);

    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &same));
    run_until_empty(queue, &now, 200u);
    nd_store_queue_stats_t stats;
    nd_store_queue_stats(queue, &stats);
    TEST_ASSERT_EQUAL_UINT32(1u, port.writes_started);
    TEST_ASSERT_EQUAL_UINT32(2u, stats.completed);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.skipped_unchanged);

    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(queue, &changed));
    run_until_empty(queue, &now, 200u);
    TEST_ASSERT_EQUAL_UINT32(2u, port.writes_started);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(b, port.written_bytes[1], 8u);
}

static void test_s4_preempts_lower_tier_and_drops_counted(void)
{
    fake_port_t port;
    nd_store_queue_storage_t storage;
    fake_port_init(&port);
    nd_store_queue_config_t config = queue_config(&port, 2u);
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    uint8_t a[8] = {1};
    uint8_t b[8] = {2};
    uint8_t c[8] = {3};
    nd_store_queue_request_t low = make_write(a, 20u, 0u, 8u, 1u, 1u);
    nd_store_queue_request_t mid = make_write(b, 21u, 8u, 8u, 1u, 2u);
    nd_store_queue_request_t emergency = make_write(c, 22u, 16u, 8u, 1u, 3u);

    low.tier = ND_STORE_TIER_S3;
    mid.tier = ND_STORE_TIER_S2;
    emergency.tier = ND_STORE_TIER_S4;
    TEST_ASSERT_NOT_NULL(queue);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &low));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &mid));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(queue, &emergency));

    nd_store_queue_stats_t stats;
    nd_store_queue_stats(queue, &stats);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.dropped);
    TEST_ASSERT_EQUAL_UINT32(2u, stats.current);
    TEST_ASSERT_EQUAL_UINT32(2u, stats.high_watermark);

    uint32_t now = 0u;
    run_until_empty(queue, &now, 200u);
    TEST_ASSERT_EQUAL_UINT32(2u, port.writes_started);
    TEST_ASSERT_EQUAL_UINT32(16u, port.last_write_offset[0]);
    TEST_ASSERT_EQUAL_UINT32(8u, port.last_write_offset[1]);
}

static void test_preerased_pool_consumes_and_refills_in_idle_budget(void)
{
    fake_port_t port;
    nd_store_queue_storage_t storage;
    fake_port_init(&port);
    nd_store_queue_config_t config = {
        .port = &port.port,
        .depth = 4u,
        .preerase_sectors = 2u,
        .erase_device_id = SIM_STORE_DEVICE_NOR,
        .sector_size = SIM_STORE_NOR_SECTOR_BYTES,
        .sector_base = 0u,
    };
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    uint8_t data[32] = {5};
    uint32_t now = 0u;
    nd_store_queue_stats_t stats;

    TEST_ASSERT_NOT_NULL(queue);
    for (uint32_t step = 0u; step < 8u; step++) {
        TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                              nd_store_queue_step(queue, now, 200u));
        now += 1000u;
    }
    nd_store_queue_stats(queue, &stats);
    TEST_ASSERT_EQUAL_UINT32(2u, stats.preerased_ready);
    TEST_ASSERT_EQUAL_UINT32(2u, port.erases_started);
    TEST_ASSERT_EQUAL_UINT32(2u, port.erases_finished);

    nd_store_queue_request_t write =
        make_write(data, 31u, SIM_STORE_NOR_SECTOR_BYTES, sizeof(data), 1u, 7u);
    write.device_id = SIM_STORE_DEVICE_NOR;
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &write));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_step(queue, now, 200u));
    now += 1000u;
    nd_store_queue_stats(queue, &stats);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.preerased_ready);
    TEST_ASSERT_EQUAL_UINT32(1u, port.writes_started);
    TEST_ASSERT_EQUAL_UINT32(SIM_STORE_NOR_SECTOR_BYTES,
                             port.write_offset);

    run_until_empty(queue, &now, 200u);
    for (uint32_t step = 0u; step < 4u; step++) {
        TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                              nd_store_queue_step(queue, now, 200u));
        now += 1000u;
    }
    nd_store_queue_stats(queue, &stats);
    TEST_ASSERT_EQUAL_UINT32(2u, stats.preerased_ready);
    TEST_ASSERT_EQUAL_UINT32(3u, port.erases_started);
}

static void test_stats_snapshot_and_bounds(void)
{
    fake_port_t port;
    nd_store_queue_storage_t storage;
    fake_port_init(&port);
    nd_store_queue_config_t config = queue_config(&port, 3u);
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    uint8_t a[4] = {1};
    uint8_t b[4] = {2};
    uint8_t c[4] = {3};
    uint8_t d[4] = {4};
    nd_store_queue_request_t ra = make_write(a, 1u, 0u, 4u, 1u, 0u);
    nd_store_queue_request_t rb = make_write(b, 2u, 4u, 4u, 2u, 0u);
    nd_store_queue_request_t rc = make_write(c, 3u, 8u, 4u, 3u, 0u);
    nd_store_queue_request_t rd = make_write(d, 4u, 12u, 4u, 4u, 0u);
    uint32_t now = 0u;

    ra.tier = ND_STORE_TIER_S2;
    ra.full_policy = ND_STORE_POLICY_DROP_OLD;
    rb.tier = ND_STORE_TIER_S2;
    rb.full_policy = ND_STORE_POLICY_DROP_OLD;
    rc.tier = ND_STORE_TIER_S2;
    rc.full_policy = ND_STORE_POLICY_DROP_OLD;
    rd.tier = ND_STORE_TIER_S2;
    rd.full_policy = ND_STORE_POLICY_DROP_OLD;
    TEST_ASSERT_NOT_NULL(queue);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &ra));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &rb));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &rc));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &rd));
    run_until_empty(queue, &now, 200u);
    uint8_t event = 0;
    uint16_t generation = 0;
    int status = 0;
    while (nd_store_queue_poll_done(queue, &event, &generation, &status) != 0) {
    }

    nd_store_queue_stats_t stats;
    nd_store_queue_stats(queue, &stats);
    TEST_ASSERT_EQUAL_UINT32(3u, stats.depth);
    TEST_ASSERT_EQUAL_UINT32(0u, stats.current);
    TEST_ASSERT_EQUAL_UINT32(3u, stats.high_watermark);
    TEST_ASSERT_TRUE(stats.high_watermark <= stats.depth);
    TEST_ASSERT_EQUAL_UINT32(4u, stats.rx_total);
    TEST_ASSERT_EQUAL_UINT32(3u, stats.completed);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.dropped);
    TEST_ASSERT_EQUAL_UINT32(0u, stats.coalesced);
    TEST_ASSERT_EQUAL_UINT32(0u, stats.skipped_unchanged);
    TEST_ASSERT_EQUAL_UINT32(0u, stats.preerased_ready);
    TEST_ASSERT_EQUAL_UINT32(0u, stats.busy_rejects);
    TEST_ASSERT_EQUAL_INT(1, nd_store_queue_empty(queue));
}

typedef struct {
    nd_store_queue_t *queue;
    atomic_int done;
} worker_ctx_t;

static void *rtos_worker(void *argument)
{
    worker_ctx_t *ctx = argument;
    uint32_t now = 0u;
    uint8_t event = 0u;
    uint16_t generation = 0u;
    int status = 0;
    for (uint32_t step = 0u; step < 2000u; step++) {
        (void)nd_store_queue_step(ctx->queue, now, 200u);
        now += 1000u;
        if (nd_store_queue_poll_done(ctx->queue, &event, &generation,
                                     &status) != 0) {
            atomic_store(&ctx->done, 1);
            return NULL;
        }
    }
    return NULL;
}

static void test_baremetal_and_rtos_worker_share_the_step_kernel(void)
{
    static uint8_t data[16] = {3, 1, 4, 1, 5};
    nd_store_queue_storage_t bare_storage;
    nd_store_queue_storage_t rtos_storage;
    fake_port_t bare_port;
    fake_port_t rtos_port;
    fake_port_init(&bare_port);
    fake_port_init(&rtos_port);
    nd_store_queue_config_t bare_config = queue_config(&bare_port, 4u);
    nd_store_queue_config_t rtos_config = queue_config(&rtos_port, 4u);
    nd_store_queue_t *bare = nd_store_queue_init(&bare_storage, &bare_config);
    nd_store_queue_t *rtos = nd_store_queue_init(&rtos_storage, &rtos_config);
    nd_store_queue_request_t request =
        make_write(data, 91u, 64u, sizeof(data), 1u, 6u);
    worker_ctx_t ctx = {.queue = rtos, .done = 0};
    pthread_t thread;

    TEST_ASSERT_NOT_NULL(bare);
    TEST_ASSERT_NOT_NULL(rtos);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(bare, &request));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(rtos, &request));
    uint32_t now = 0u;
    run_until_empty(bare, &now, 200u);
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&thread, NULL, rtos_worker, &ctx));
    TEST_ASSERT_EQUAL_INT(0, pthread_join(thread, NULL));
    TEST_ASSERT_EQUAL_INT(1, atomic_load(&ctx.done));

    nd_store_queue_stats_t bare_stats;
    nd_store_queue_stats_t rtos_stats;
    nd_store_queue_stats(bare, &bare_stats);
    nd_store_queue_stats(rtos, &rtos_stats);
    TEST_ASSERT_EQUAL_UINT32(bare_stats.completed, rtos_stats.completed);
    TEST_ASSERT_EQUAL_UINT32(bare_stats.rx_total, rtos_stats.rx_total);
    TEST_ASSERT_EQUAL_UINT32(1u, bare_port.writes_started);
    TEST_ASSERT_EQUAL_UINT32(1u, rtos_port.writes_started);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(data, bare_port.written_bytes[0],
                                  sizeof(data));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(data, rtos_port.written_bytes[0],
                                  sizeof(data));
}

static uint64_t monotonic_ns(void)
{
    struct timespec now;
    (void)clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint64_t)now.tv_sec * 1000000000ull + (uint64_t)now.tv_nsec;
}

static void test_sim_device_delays_keep_step_within_200us(void)
{
    static uint8_t memory[8192];
    static uint8_t payload[512];
    sim_store_timing_t model;
    nd_store_queue_storage_t storage;
    uint32_t now_us = 0u;
    uint64_t max_step_ns = 0u;
    uint32_t write_start_us = 0u;
    uint32_t steps = 0u;

    memset(memory, 0xFF, sizeof(memory));
    memset(payload, 0xA5, sizeof(payload));
    sim_store_timing_init(&model, memory, sizeof(memory));
    nd_store_queue_config_t config = {
        .port = &model.port,
        .depth = 4u,
        .preerase_sectors = 0u,
        .erase_device_id = SIM_STORE_DEVICE_NOR,
        .sector_size = 0u,
        .sector_base = 0u,
    };
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    nd_store_queue_request_t erase = {
        .device_id = SIM_STORE_DEVICE_NOR,
        .op = ND_STORE_OP_ERASE,
        .tier = ND_STORE_TIER_S1,
        .full_policy = ND_STORE_POLICY_COALESCE,
        .key_hash = 1u,
        .offset = 0u,
        .len = SIM_STORE_NOR_SECTOR_BYTES,
        .caller_buf = NULL,
        .generation = 1u,
        .done_event_id = 10u,
    };
    nd_store_queue_request_t write =
        make_write(payload, 2u, 0u, sizeof(payload), 1u, 11u);

    TEST_ASSERT_NOT_NULL(queue);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(queue, &erase));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(queue, &write));
    while ((nd_store_queue_empty(queue) == 0)
           || nd_store_queue_done_events(queue) != 0u) {
        uint64_t start = monotonic_ns();
        TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                              nd_store_queue_step(queue, now_us, 200u));
        uint64_t elapsed = monotonic_ns() - start;
        if (elapsed > max_step_ns) {
            max_step_ns = elapsed;
        }
        if (write_start_us == 0u && model.writes_started != 0u) {
            write_start_us = now_us;
        }
        uint8_t event = 0u;
        uint16_t generation = 0u;
        int status = 0;
        while (nd_store_queue_poll_done(queue, &event, &generation,
                                        &status) != 0) {
        }
        now_us += 500u;
        steps++;
        TEST_ASSERT_TRUE(steps < 5000u);
    }
    TEST_ASSERT_TRUE(max_step_ns <= 200000ull);
    TEST_ASSERT_TRUE(write_start_us >= SIM_STORE_NOR_SECTOR_ERASE_MS * 1000u);
    TEST_ASSERT_EQUAL_UINT32(1u, model.erases_started);
    TEST_ASSERT_EQUAL_UINT32(1u, model.writes_started);
    TEST_ASSERT_EQUAL_UINT32(4u, model.pages_programmed);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(payload, memory, sizeof(payload));
}

void setUp(void) {}

void tearDown(void) {}

static void test_background_preerase_blocks_foreground_s0_until_idle(void)
{
    fake_port_t port;
    nd_store_queue_storage_t storage;
    fake_port_init(&port);
    nd_store_queue_config_t config = {
        .port = &port.port,
        .depth = 2u,
        .preerase_sectors = 1u,
        .erase_device_id = SIM_STORE_DEVICE_NOR,
        .sector_size = SIM_STORE_NOR_SECTOR_BYTES,
        .sector_base = 0u,
    };
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    uint8_t data[8] = {0x11, 0x22, 0x33, 0x44};
    nd_store_queue_request_t request =
        make_write(data, 1u, 0u, sizeof(data), 1u, 9u);
    uint32_t now = 0u;

    request.tier = ND_STORE_TIER_S0;
    request.device_id = SIM_STORE_DEVICE_NOR;
    TEST_ASSERT_NOT_NULL(queue);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_step(queue, now, 200u));
    TEST_ASSERT_EQUAL_UINT8(2u, port.active_kind);
    TEST_ASSERT_EQUAL_UINT32(1u, port.erases_started);
    now += 1000u;

    nd_store_queue_stats_t stats;
    nd_store_queue_stats(queue, &stats);
    TEST_ASSERT_EQUAL_UINT32(0u, stats.preerased_ready);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(queue, &request));

    int completed = 0;
    int status = -99;
    uint8_t event_id = 0u;
    uint16_t generation = 0u;
    for (uint32_t step = 0u; step < 32u; step++) {
        TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                              nd_store_queue_step(queue, now, 200u));
        now += 1000u;
        if (nd_store_queue_poll_done(queue, &event_id, &generation,
                                     &status) != 0) {
            completed = 1;
            break;
        }
    }
    TEST_ASSERT_EQUAL_INT(1, completed);
    TEST_ASSERT_EQUAL_UINT8(9u, event_id);
    TEST_ASSERT_EQUAL_UINT16(1u, generation);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, status);
    TEST_ASSERT_EQUAL_UINT32(1u, port.writes_started);
    TEST_ASSERT_EQUAL_UINT32(0u, port.write_offset);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(data, port.written_bytes[0], sizeof(data));
    TEST_ASSERT_EQUAL_INT(1, nd_store_queue_empty(queue));
}

static void test_drop_old_never_evicts_s0_or_s4(void)
{
    fake_port_t port;
    nd_store_queue_storage_t storage;
    fake_port_init(&port);
    nd_store_queue_config_t config = queue_config(&port, 2u);
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    uint8_t a[8] = {1};
    uint8_t b[8] = {2};
    uint8_t c[8] = {3};
    nd_store_queue_request_t s0 = make_write(a, 30u, 0u, 8u, 1u, 1u);
    nd_store_queue_request_t old = make_write(b, 31u, 8u, 8u, 1u, 2u);
    nd_store_queue_request_t fresh = make_write(c, 32u, 16u, 8u, 1u, 3u);

    s0.tier = ND_STORE_TIER_S0;
    old.tier = ND_STORE_TIER_S2;
    old.full_policy = ND_STORE_POLICY_DROP_OLD;
    fresh.tier = ND_STORE_TIER_S2;
    fresh.full_policy = ND_STORE_POLICY_DROP_OLD;
    TEST_ASSERT_NOT_NULL(queue);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &s0));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK, nd_store_queue_submit(queue, &old));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(queue, &fresh));

    nd_store_queue_stats_t stats;
    nd_store_queue_stats(queue, &stats);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.dropped);
    uint32_t now = 0u;
    run_until_empty(queue, &now, 200u);
    TEST_ASSERT_EQUAL_UINT32(2u, port.writes_started);
    uint8_t events[8] = {0};
    uint8_t event_id = 0u;
    uint16_t generation = 0u;
    int status = 0;
    uint32_t event_count = 0u;
    while (nd_store_queue_poll_done(queue, &event_id, &generation,
                                    &status) != 0) {
        if (event_count < sizeof(events)) {
            events[event_count] = event_id;
        }
        event_count++;
    }
    TEST_ASSERT_EQUAL_UINT32(2u, event_count);
    TEST_ASSERT_EQUAL_UINT8(1u, events[0]);
    TEST_ASSERT_EQUAL_UINT8(3u, events[1]);

    nd_store_queue_storage_t protected_storage;
    nd_store_queue_t *protected =
        nd_store_queue_init(&protected_storage, &config);
    nd_store_queue_request_t s4 = make_write(c, 34u, 24u, 8u, 1u, 5u);
    s4.tier = ND_STORE_TIER_S4;
    fresh.key_hash = 35u;
    fresh.offset = 32u;
    fresh.done_event_id = 6u;
    TEST_ASSERT_NOT_NULL(protected);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(protected, &s0));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(protected, &s4));
    TEST_ASSERT_EQUAL_INT(ND_ERR_DROPPED,
                          nd_store_queue_submit(protected, &fresh));
    nd_store_queue_stats(protected, &stats);
    TEST_ASSERT_EQUAL_UINT32(2u, stats.current);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.dropped);
}

static void test_change_detection_aba_and_erase_invalidation(void)
{
    fake_port_t port;
    nd_store_queue_storage_t storage;
    fake_port_init(&port);
    nd_store_queue_config_t config = queue_config(&port, 4u);
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    uint8_t a[8] = {0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA};
    uint8_t b[8] = {0xBB, 0xBB, 0xBB, 0xBB, 0xBB, 0xBB, 0xBB, 0xBB};
    nd_store_queue_request_t write_a = make_write(a, 60u, 16u, 8u, 1u, 1u);
    nd_store_queue_request_t write_b = make_write(b, 60u, 16u, 8u, 2u, 1u);
    nd_store_queue_request_t write_a_again =
        make_write(a, 60u, 16u, 8u, 3u, 1u);
    uint32_t now = 0u;

    TEST_ASSERT_NOT_NULL(queue);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(queue, &write_a));
    run_until_empty(queue, &now, 200u);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(queue, &write_b));
    run_until_empty(queue, &now, 200u);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(queue, &write_a_again));
    run_until_empty(queue, &now, 200u);
    TEST_ASSERT_EQUAL_UINT32(3u, port.writes_started);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(a, port.written_bytes[2], 8u);
    nd_store_queue_stats_t stats;
    nd_store_queue_stats(queue, &stats);
    TEST_ASSERT_EQUAL_UINT32(0u, stats.skipped_unchanged);

    nd_store_queue_request_t erase = write_a;
    erase.op = ND_STORE_OP_ERASE;
    erase.key_hash = 61u;
    erase.caller_buf = NULL;
    erase.generation = 4u;
    erase.done_event_id = 2u;
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(queue, &erase));
    run_until_empty(queue, &now, 200u);
    TEST_ASSERT_EQUAL_UINT32(1u, port.erases_started);
    TEST_ASSERT_EQUAL_UINT32(1u, port.erases_finished);

    write_a_again.generation = 5u;
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(queue, &write_a_again));
    run_until_empty(queue, &now, 200u);
    TEST_ASSERT_EQUAL_UINT32(4u, port.writes_started);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(a, port.written_bytes[3], 8u);
    nd_store_queue_stats(queue, &stats);
    TEST_ASSERT_EQUAL_UINT32(0u, stats.skipped_unchanged);
}

static void test_coalesce_checks_op_and_keeps_higher_tier(void)
{
    fake_port_t port;
    nd_store_queue_storage_t storage;
    fake_port_init(&port);
    nd_store_queue_config_t config = queue_config(&port, 4u);
    nd_store_queue_t *queue = nd_store_queue_init(&storage, &config);
    uint8_t a[8] = {1, 2, 3, 4};
    uint8_t b[8] = {5, 6, 7, 8};
    nd_store_queue_request_t write = make_write(a, 70u, 0u, 8u, 1u, 1u);
    nd_store_queue_request_t erase = write;
    erase.op = ND_STORE_OP_ERASE;
    erase.caller_buf = NULL;
    erase.done_event_id = 2u;
    uint32_t now = 0u;

    TEST_ASSERT_NOT_NULL(queue);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(queue, &write));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(queue, &erase));
    nd_store_queue_stats_t stats;
    nd_store_queue_stats(queue, &stats);
    TEST_ASSERT_EQUAL_UINT32(2u, stats.current);
    TEST_ASSERT_EQUAL_UINT32(0u, stats.coalesced);
    run_until_empty(queue, &now, 200u);
    TEST_ASSERT_EQUAL_UINT32(1u, port.writes_started);
    TEST_ASSERT_EQUAL_UINT32(1u, port.erases_started);

    nd_store_queue_storage_t tier_storage;
    fake_port_t tier_port;
    fake_port_init(&tier_port);
    nd_store_queue_config_t tier_config = queue_config(&tier_port, 4u);
    nd_store_queue_t *tier_queue =
        nd_store_queue_init(&tier_storage, &tier_config);
    nd_store_queue_request_t high = make_write(a, 71u, 32u, 8u, 1u, 3u);
    nd_store_queue_request_t low = make_write(b, 71u, 32u, 8u, 2u, 3u);
    nd_store_queue_request_t other = make_write(b, 72u, 40u, 8u, 1u, 4u);
    high.tier = ND_STORE_TIER_S0;
    low.tier = ND_STORE_TIER_S2;
    other.tier = ND_STORE_TIER_S1;
    TEST_ASSERT_NOT_NULL(tier_queue);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(tier_queue, &high));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(tier_queue, &low));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(tier_queue, &other));
    nd_store_queue_stats(tier_queue, &stats);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.coalesced);
    TEST_ASSERT_EQUAL_UINT32(2u, stats.current);
    run_until_empty(tier_queue, &now, 200u);
    TEST_ASSERT_EQUAL_UINT32(2u, tier_port.writes_started);
    TEST_ASSERT_EQUAL_UINT32(32u, tier_port.last_write_offset[0]);
    TEST_ASSERT_EQUAL_UINT32(40u, tier_port.last_write_offset[1]);

    nd_store_queue_storage_t tier_storage2;
    fake_port_t port2;
    fake_port_init(&port2);
    nd_store_queue_config_t config2 = queue_config(&port2, 4u);
    nd_store_queue_t *tier_queue2 =
        nd_store_queue_init(&tier_storage2, &config2);
    low.tier = ND_STORE_TIER_S2;
    low.generation = 1u;
    high.tier = ND_STORE_TIER_S0;
    high.generation = 2u;
    TEST_ASSERT_NOT_NULL(tier_queue2);
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(tier_queue2, &low));
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(tier_queue2, &high));
    other.offset = 48u;
    other.done_event_id = 5u;
    TEST_ASSERT_EQUAL_INT(ND_STORE_QUEUE_OK,
                          nd_store_queue_submit(tier_queue2, &other));
    run_until_empty(tier_queue2, &now, 200u);
    TEST_ASSERT_EQUAL_UINT32(2u, port2.writes_started);
    TEST_ASSERT_EQUAL_UINT32(32u, port2.last_write_offset[0]);
    TEST_ASSERT_EQUAL_UINT32(48u, port2.last_write_offset[1]);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_s0_full_queue_backpressures_without_dropping);
    RUN_TEST(test_s2_drop_old_counts_and_discards_oldest);
    RUN_TEST(test_same_key_coalesces_and_updates_generation);
    RUN_TEST(test_change_detection_skips_unchanged_write);
    RUN_TEST(test_s4_preempts_lower_tier_and_drops_counted);
    RUN_TEST(test_preerased_pool_consumes_and_refills_in_idle_budget);
    RUN_TEST(test_stats_snapshot_and_bounds);
    RUN_TEST(test_baremetal_and_rtos_worker_share_the_step_kernel);
    RUN_TEST(test_sim_device_delays_keep_step_within_200us);
    RUN_TEST(test_background_preerase_blocks_foreground_s0_until_idle);
    RUN_TEST(test_drop_old_never_evicts_s0_or_s4);
    RUN_TEST(test_change_detection_aba_and_erase_invalidation);
    RUN_TEST(test_coalesce_checks_op_and_keeps_higher_tier);
    return UNITY_END();
}
