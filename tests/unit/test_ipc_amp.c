#include "unity.h"

#include <stdint.h>
#include <string.h>

#include "components/ipc/amp/dualcore.h"

#define GUARD_BYTES 128u

static struct {
    nd_amp_ipc_storage_t storage;
    uint8_t guard[GUARD_BYTES];
} fixture;

static uint32_t clean_calls;
static uint32_t invalidate_calls;
static uint32_t doorbell_calls;

/* Strong overrides of the component's weak link-time hooks. */
void nd_port_ipc_dcache_clean(void *address, uint32_t bytes)
{
    TEST_ASSERT_NOT_NULL(address);
    TEST_ASSERT_GREATER_THAN_UINT32(0u, bytes);
    clean_calls++;
}

void nd_port_ipc_dcache_inv(void *address, uint32_t bytes)
{
    TEST_ASSERT_NOT_NULL(address);
    TEST_ASSERT_GREATER_THAN_UINT32(0u, bytes);
    invalidate_calls++;
}

void nd_port_ipc_doorbell_ring(void)
{
    doorbell_calls++;
}

static nd_ipc_msg_t message(uint32_t seq)
{
    nd_ipc_msg_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.seq = seq;
    msg.kind = (uint16_t)(seq & 0xFFFFu);
    msg.value = (int32_t)seq;
    msg.stamp = seq * 3u;
    msg.payload[0] = (uint8_t)seq;
    msg.payload[47] = (uint8_t)(seq >> 8);
    return msg;
}

static void assert_message(const nd_ipc_msg_t *expected, const nd_ipc_msg_t *got)
{
    TEST_ASSERT_EQUAL_UINT32(expected->seq, got->seq);
    TEST_ASSERT_EQUAL_UINT16(expected->kind, got->kind);
    TEST_ASSERT_EQUAL_INT32(expected->value, got->value);
    TEST_ASSERT_EQUAL_UINT32(expected->stamp, got->stamp);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected->payload, got->payload, 48);
}

static void check_guard(void)
{
    for (uint32_t index = 0; index < GUARD_BYTES; index++) {
        TEST_ASSERT_EQUAL_UINT8(0xA5u, fixture.guard[index]);
    }
}

void setUp(void)
{
    memset(&fixture, 0xA5, sizeof(fixture));
    clean_calls = 0u;
    invalidate_calls = 0u;
    doorbell_calls = 0u;
}

void tearDown(void)
{
    check_guard();
}

static void test_ring_wrap_preserves_fifo(void)
{
    nd_amp_ring_storage_t storage;
    nd_amp_ring_t *ring = nd_amp_ring_init(&storage);
    nd_ipc_msg_t msg;
    uint32_t seq;

    TEST_ASSERT_NOT_NULL(ring);
    TEST_ASSERT_EQUAL_UINT32(ND_AMP_IPC_RING_CAPACITY, nd_amp_ring_capacity(ring));
    TEST_ASSERT_TRUE(nd_amp_ring_empty(ring));

    /* Three capacity-width rounds force head/tail past the mask at least twice. */
    for (seq = 0u; seq < 3u * ND_AMP_IPC_RING_CAPACITY; seq++) {
        nd_ipc_msg_t sent = message(seq);
        TEST_ASSERT_EQUAL_INT(0, nd_amp_ring_push(ring, &sent));
        TEST_ASSERT_EQUAL_UINT32(1u, nd_amp_ring_count(ring));
        TEST_ASSERT_EQUAL_INT(1, nd_amp_ring_pop(ring, &msg));
        assert_message(&sent, &msg);
        TEST_ASSERT_TRUE(nd_amp_ring_empty(ring));
    }
    TEST_ASSERT_TRUE(clean_calls > 0u);
    TEST_ASSERT_TRUE(invalidate_calls > 0u);
    TEST_ASSERT_TRUE(doorbell_calls > 0u);
}

static void test_full_and_empty_rejection(void)
{
    nd_amp_ring_storage_t storage;
    nd_amp_ring_t *ring = nd_amp_ring_init(&storage);
    nd_ipc_msg_t sent;
    nd_ipc_msg_t received;
    uint32_t index;

    TEST_ASSERT_NOT_NULL(ring);
    TEST_ASSERT_EQUAL_INT(0, nd_amp_ring_pop(ring, &received));

    for (index = 0u; index < ND_AMP_IPC_RING_CAPACITY; index++) {
        sent = message(index);
        TEST_ASSERT_EQUAL_INT(0, nd_amp_ring_push(ring, &sent));
    }
    sent = message(999u);
    TEST_ASSERT_EQUAL_INT(-1, nd_amp_ring_push(ring, &sent));
    TEST_ASSERT_EQUAL_UINT32(ND_AMP_IPC_RING_CAPACITY, nd_amp_ring_count(ring));

    for (index = 0u; index < ND_AMP_IPC_RING_CAPACITY; index++) {
        TEST_ASSERT_EQUAL_INT(1, nd_amp_ring_pop(ring, &received));
        TEST_ASSERT_EQUAL_UINT32(index, received.seq);
    }
    TEST_ASSERT_EQUAL_INT(0, nd_amp_ring_pop(ring, &received));
    TEST_ASSERT_TRUE(nd_amp_ring_empty(ring));
}

static void test_boot_and_power_handshake(void)
{
    nd_amp_ipc_storage_t storage;
    nd_ipc_msg_t msg;
    nd_amp_ipc_t *primary;
    nd_amp_ipc_t *secondary;

    memset(&storage, 0, sizeof(storage));
    TEST_ASSERT_NULL(nd_amp_ipc_attach(&storage));
    primary = nd_amp_ipc_init(&storage);
    TEST_ASSERT_NOT_NULL(primary);
    TEST_ASSERT_EQUAL_UINT32(ND_AMP_VERSION, nd_amp_ipc_version(primary));
    secondary = nd_amp_ipc_attach(&storage);
    TEST_ASSERT_NOT_NULL(secondary);

    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_wait_release(primary, 4u));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_can_gate(primary));

    msg = message(1u);
    /* The ring is only usable after Core 0 releases Core 1. */
    TEST_ASSERT_EQUAL_INT(-1, nd_amp_core0_send(primary, &msg));
    TEST_ASSERT_EQUAL_INT(-1, nd_amp_core1_set_idle(secondary, 1));
    TEST_ASSERT_EQUAL_INT(-1, nd_amp_core1_ready(secondary));
    TEST_ASSERT_FALSE(nd_amp_core0_can_gate(primary));

    TEST_ASSERT_EQUAL_INT(0, nd_amp_release_core1(primary));
    TEST_ASSERT_EQUAL_INT(1, nd_amp_core1_wait_release(secondary, 4u));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_send(primary, &msg));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_ready(secondary));
    TEST_ASSERT_TRUE(nd_amp_core1_is_ready(primary));
    /* An ack is meaningless without a request. */
    TEST_ASSERT_EQUAL_INT(-1, nd_amp_core1_ack_gate(secondary));
    TEST_ASSERT_FALSE(nd_amp_core0_gate_requested(primary));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_request_gate(primary));
    TEST_ASSERT_TRUE(nd_amp_core0_gate_requested(secondary));
    TEST_ASSERT_TRUE(nd_amp_core0_gate_requested(primary));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_set_idle(secondary, 1));
    TEST_ASSERT_TRUE(nd_amp_core1_is_idle(primary));
    /* An idle published after the request is the park ack. */
    TEST_ASSERT_TRUE(nd_amp_core0_gate_acked(primary));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_ack_gate(secondary));
    /* A queued mailbox message forbids power gating even when parked. */
    TEST_ASSERT_FALSE(nd_amp_core0_can_gate(primary));
    TEST_ASSERT_EQUAL_INT(1, nd_amp_core1_recv(secondary, &msg));
    TEST_ASSERT_EQUAL_INT(1, nd_amp_core0_can_gate(primary));

    TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_release_gate(primary));
    TEST_ASSERT_FALSE(nd_amp_core0_gate_requested(secondary));
    TEST_ASSERT_FALSE(nd_amp_core0_gate_acked(primary));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_can_gate(primary));
}

static void test_mailbox_round_trip(void)
{
    nd_amp_ipc_storage_t storage;
    nd_ipc_msg_t sent;
    nd_ipc_msg_t got;
    uint32_t seq;

    TEST_ASSERT_NOT_NULL(nd_amp_ipc_init(&storage));
    nd_amp_ipc_t *ipc = nd_amp_ipc_attach(&storage);
    TEST_ASSERT_NOT_NULL(ipc);
    TEST_ASSERT_EQUAL_INT(0, nd_amp_release_core1(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_ready(ipc));

    for (seq = 0u; seq < 2u * ND_AMP_IPC_RING_CAPACITY; seq++) {
        sent = message(seq);
        TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_send(ipc, &sent));
        TEST_ASSERT_EQUAL_UINT32(1u, nd_amp_core0_to_core1_count(ipc));
        TEST_ASSERT_EQUAL_INT(1, nd_amp_core1_recv(ipc, &got));
        assert_message(&sent, &got);

        sent = message(seq + 1000u);
        TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_send(ipc, &sent));
        TEST_ASSERT_EQUAL_UINT32(1u, nd_amp_core1_to_core0_count(ipc));
        TEST_ASSERT_EQUAL_INT(1, nd_amp_core0_recv(ipc, &got));
        assert_message(&sent, &got);
    }
}

/* Deterministic interleaving of both cores. Each step picks a pseudo-random
 * endpoint; the model queue records the only legal FIFO outcome, so a wrap,
 * full/empty or ordering fault fails the test without threads. */
static void test_simulated_dual_core_interleaving(void)
{
    enum { CAP = ND_AMP_IPC_RING_CAPACITY };
    nd_amp_ipc_storage_t storage;
    nd_amp_ipc_t *ipc;
    nd_ipc_msg_t c0[(size_t)CAP];
    nd_ipc_msg_t c1[(size_t)CAP];
    uint32_t c0_head = 0u, c0_tail = 0u, c1_head = 0u, c1_tail = 0u;
    uint32_t random = 0x1234567u;
    uint32_t seq = 0u;
    uint32_t step;

    TEST_ASSERT_NOT_NULL(nd_amp_ipc_init(&storage));
    ipc = nd_amp_ipc_attach(&storage);
    TEST_ASSERT_NOT_NULL(ipc);
    TEST_ASSERT_EQUAL_INT(0, nd_amp_release_core1(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_ready(ipc));

    for (step = 0u; step < 4096u; step++) {
        random ^= random << 13;
        random ^= random >> 17;
        random ^= random << 5;
        switch (random & 3u) {
        case 0u: {
            nd_ipc_msg_t sent = message(seq++);
            int pushed = nd_amp_core0_send(ipc, &sent);
            if (c0_head - c0_tail >= CAP) {
                TEST_ASSERT_EQUAL_INT(-1, pushed);
            } else {
                TEST_ASSERT_EQUAL_INT(0, pushed);
                c0[c0_head % CAP] = sent;
                c0_head++;
            }
            break;
        }
        case 1u: {
            nd_ipc_msg_t got;
            int popped = nd_amp_core1_recv(ipc, &got);
            if (c0_head == c0_tail) {
                TEST_ASSERT_EQUAL_INT(0, popped);
            } else {
                TEST_ASSERT_EQUAL_INT(1, popped);
                assert_message(&c0[c0_tail % CAP], &got);
                c0_tail++;
            }
            break;
        }
        case 2u: {
            nd_ipc_msg_t sent = message(seq++);
            int pushed = nd_amp_core1_send(ipc, &sent);
            if (c1_head - c1_tail >= CAP) {
                TEST_ASSERT_EQUAL_INT(-1, pushed);
            } else {
                TEST_ASSERT_EQUAL_INT(0, pushed);
                c1[c1_head % CAP] = sent;
                c1_head++;
            }
            break;
        }
        default: {
            nd_ipc_msg_t got;
            int popped = nd_amp_core0_recv(ipc, &got);
            if (c1_head == c1_tail) {
                TEST_ASSERT_EQUAL_INT(0, popped);
            } else {
                TEST_ASSERT_EQUAL_INT(1, popped);
                assert_message(&c1[c1_tail % CAP], &got);
                c1_tail++;
            }
            break;
        }
        }
        TEST_ASSERT_EQUAL_UINT32(c0_head - c0_tail, nd_amp_core0_to_core1_count(ipc));
        TEST_ASSERT_EQUAL_UINT32(c1_head - c1_tail, nd_amp_core1_to_core0_count(ipc));
    }

    /* Drain both directions: every queued message arrives exactly once. */
    while (c0_tail < c0_head) {
        nd_ipc_msg_t got;
        TEST_ASSERT_EQUAL_INT(1, nd_amp_core1_recv(ipc, &got));
        assert_message(&c0[c0_tail % CAP], &got);
        c0_tail++;
    }
    while (c1_tail < c1_head) {
        nd_ipc_msg_t got;
        TEST_ASSERT_EQUAL_INT(1, nd_amp_core0_recv(ipc, &got));
        assert_message(&c1[c1_tail % CAP], &got);
        c1_tail++;
    }
}

static void test_warm_reset_reinit_keeps_the_live_handshake(void)
{
    nd_amp_ipc_storage_t storage;
    nd_amp_ipc_t *primary;
    nd_amp_ipc_t *again;

    memset(&storage, 0, sizeof(storage));
    primary = nd_amp_ipc_init(&storage);
    TEST_ASSERT_NOT_NULL(primary);
    TEST_ASSERT_EQUAL_INT(0, nd_amp_release_core1(primary));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_ready(primary));
    again = nd_amp_ipc_init(&storage);
    TEST_ASSERT_EQUAL_PTR(primary, again);
    TEST_ASSERT_TRUE(nd_amp_core1_is_ready(again));
}

static void test_ring_count_stays_within_capacity(void)
{
    nd_amp_ring_storage_t storage;
    nd_amp_ring_t *ring = nd_amp_ring_init(&storage);
    nd_ipc_msg_t message;

    memset(&message, 0, sizeof(message));
    for (uint32_t round = 0u; round < 3u; round++) {
        while (nd_amp_ring_push(ring, &message) == 0) {
        }
        TEST_ASSERT_TRUE(nd_amp_ring_count(ring)
                         <= nd_amp_ring_capacity(ring));
        while (nd_amp_ring_pop(ring, &message) == 1) {
        }
    }
}

/* A second request while the gate is outstanding must not clear the ack the
 * parked Core 1 already published. */
static void test_repeated_gate_request_keeps_the_ack(void)
{
    nd_amp_ipc_storage_t storage;
    nd_amp_ipc_t *ipc;

    memset(&storage, 0, sizeof(storage));
    ipc = nd_amp_ipc_init(&storage);
    TEST_ASSERT_NOT_NULL(ipc);
    TEST_ASSERT_EQUAL_INT(0, nd_amp_release_core1(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_ready(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_request_gate(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_set_idle(ipc, 1));
    TEST_ASSERT_TRUE(nd_amp_core0_gate_acked(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_request_gate(ipc));
    TEST_ASSERT_TRUE(nd_amp_core0_gate_acked(ipc));
    TEST_ASSERT_EQUAL_INT(1, nd_amp_core0_can_gate(ipc));
}

/* Warm init drops a gate left over from before the reboot and rebuilds a
 * blob whose ring indices do not fit the published geometry. */
static void test_warm_init_clears_a_stale_gate_and_bad_geometry(void)
{
    nd_amp_ipc_storage_t storage;
    nd_amp_ipc_t *ipc;
    uint32_t bad_head = 100u;
    uint32_t bad_tail = 0u;
    nd_ipc_msg_t msg = message(1u);
    nd_ipc_msg_t got;

    memset(&storage, 0, sizeof(storage));
    ipc = nd_amp_ipc_init(&storage);
    TEST_ASSERT_NOT_NULL(ipc);
    TEST_ASSERT_EQUAL_INT(0, nd_amp_release_core1(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_ready(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_request_gate(ipc));
    TEST_ASSERT_TRUE(nd_amp_core0_gate_requested(ipc));

    /* Core 0 warm boot while the gate is still published. */
    ipc = nd_amp_ipc_init(&storage);
    TEST_ASSERT_NOT_NULL(ipc);
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_gate_requested(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_gate_acked(ipc));

    /* The control block starts the first ring at cache-line 1; head is the
     * ring's first word and tail its second cache line. */
    memcpy(storage.bytes + ND_AMP_IPC_CACHE_LINE, &bad_head, sizeof(bad_head));
    memcpy(storage.bytes + 2u * ND_AMP_IPC_CACHE_LINE, &bad_tail,
           sizeof(bad_tail));
    ipc = nd_amp_ipc_init(&storage);
    TEST_ASSERT_NOT_NULL(ipc);
    TEST_ASSERT_EQUAL_INT(0, nd_amp_release_core1(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_ready(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_send(ipc, &msg));
    TEST_ASSERT_EQUAL_INT(1, nd_amp_core1_recv(ipc, &got));
    assert_message(&msg, &got);
}

/* A cold-booted Core 1 must not inherit the previous run's idle latch. */
static void test_core1_ready_clears_the_previous_park(void)
{
    nd_amp_ipc_storage_t storage;
    nd_amp_ipc_t *ipc;

    memset(&storage, 0, sizeof(storage));
    ipc = nd_amp_ipc_init(&storage);
    TEST_ASSERT_NOT_NULL(ipc);
    TEST_ASSERT_EQUAL_INT(0, nd_amp_release_core1(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_ready(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_set_idle(ipc, 1));
    TEST_ASSERT_TRUE(nd_amp_core1_is_idle(ipc));

    /* Core 1 reboots and re-publishes ready. */
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_ready(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_is_idle(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_gate_acked(ipc));
}

/* A release -> request transition advances the epoch, so only an ack for the
 * new request counts. */
static void test_release_request_advances_the_gate_epoch(void)
{
    nd_amp_ipc_storage_t storage;
    nd_amp_ipc_t *ipc;

    memset(&storage, 0, sizeof(storage));
    ipc = nd_amp_ipc_init(&storage);
    TEST_ASSERT_NOT_NULL(ipc);
    TEST_ASSERT_EQUAL_INT(0, nd_amp_release_core1(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_ready(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_request_gate(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_set_idle(ipc, 1));
    TEST_ASSERT_TRUE(nd_amp_core0_gate_acked(ipc));

    TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_release_gate(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_gate_requested(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_request_gate(ipc));
    TEST_ASSERT_EQUAL_INT(1, nd_amp_core0_gate_requested(ipc));
    /* The old ack is gone; the new epoch needs a fresh one. */
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core0_gate_acked(ipc));
    TEST_ASSERT_EQUAL_INT(0, nd_amp_core1_set_idle(ipc, 1));
    TEST_ASSERT_TRUE(nd_amp_core0_gate_acked(ipc));
}

/* Core 1 must refuse a retained blob whose ring geometry no longer fits. */
static void test_attach_rejects_corrupt_ring_geometry(void)
{
    nd_amp_ipc_storage_t storage;
    uint32_t bad_head = 100u;

    memset(&storage, 0, sizeof(storage));
    TEST_ASSERT_NOT_NULL(nd_amp_ipc_init(&storage));
    memcpy(storage.bytes + ND_AMP_IPC_CACHE_LINE, &bad_head, sizeof(bad_head));
    TEST_ASSERT_NULL(nd_amp_ipc_attach(&storage));
}

static void test_generated_ipc_pod_layout(void)
{
    TEST_ASSERT_EQUAL_UINT32(1u, ND_AMP_IPC_SCHEMA_VERSION);
    TEST_ASSERT_EQUAL_UINT32(ND_AMP_IPC_RING_CAPACITY - 1u,
                             ND_AMP_IPC_RING_MASK);
    TEST_ASSERT_TRUE((ND_AMP_IPC_RING_CAPACITY
                      & (ND_AMP_IPC_RING_CAPACITY - 1u)) == 0u);
    TEST_ASSERT_EQUAL_size_t(64u, sizeof(nd_ipc_msg_t));
    TEST_ASSERT_EQUAL_size_t(64u, ND_AMP_IPC_CACHE_LINE);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_generated_ipc_pod_layout);
    RUN_TEST(test_ring_wrap_preserves_fifo);
    RUN_TEST(test_full_and_empty_rejection);
    RUN_TEST(test_boot_and_power_handshake);
    RUN_TEST(test_mailbox_round_trip);
    RUN_TEST(test_simulated_dual_core_interleaving);
    RUN_TEST(test_warm_reset_reinit_keeps_the_live_handshake);
    RUN_TEST(test_repeated_gate_request_keeps_the_ack);
    RUN_TEST(test_warm_init_clears_a_stale_gate_and_bad_geometry);
    RUN_TEST(test_core1_ready_clears_the_previous_park);
    RUN_TEST(test_release_request_advances_the_gate_epoch);
    RUN_TEST(test_attach_rejects_corrupt_ring_geometry);
    RUN_TEST(test_ring_count_stays_within_capacity);
    return UNITY_END();
}
