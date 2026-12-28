#include "unity.h"

#include <stdint.h>
#include <string.h>

#include "components/core/rt_timing/nd_rt_timing.h"
#include "components/core/sample_block/nd_sample_block.h"

static nd_sample_block_desc_t make_desc(uint32_t seq, uint32_t addr,
                                        uint32_t timestamp)
{
    nd_sample_block_desc_t desc = {
        .seq = seq,
        .timestamp_us = timestamp,
        .buffer_addr = addr,
        .sample_count = 64u,
        .sample_rate_hz = 8000u,
        .channel_id = 2u,
        .flags = 0x1u,
        .reserved = 0u,
    };
    return desc;
}

static void test_cycle_wrap_and_hw_backed_honesty(void)
{
    TEST_ASSERT_EQUAL_INT(0, ND_CYCLE_COUNTER_HW_SUPPORTED);
    TEST_ASSERT_EQUAL_UINT32(0u, nd_cycle_counter_read());
    TEST_ASSERT_EQUAL_UINT32(0xFFFFFF00u,
                             nd_cycle_counter_virtual(0xFFFFFF00u));

    nd_rt_cycle_stats_t stats;
    nd_rt_cycle_stats_init(&stats);
    TEST_ASSERT_EQUAL_UINT8(0u, stats.hw_backed);
    nd_rt_cycle_record(&stats, 0xFFFFFF00u, 0x00000100u, 1000000u, 0u);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.invocations);
    TEST_ASSERT_EQUAL_UINT32(512u, stats.last_cycles);
    TEST_ASSERT_EQUAL_UINT32(512u, stats.max_cycles);
    TEST_ASSERT_EQUAL_UINT32(512u, stats.max_us);
    TEST_ASSERT_EQUAL_UINT32(512u, stats.total_cycles);
    TEST_ASSERT_EQUAL_UINT32(0u, stats.budget_violations);
    TEST_ASSERT_EQUAL_UINT8(0u, stats.hw_backed);

    nd_rt_cycle_record(&stats, 100u, 110u, 1000000u, 0u);
    TEST_ASSERT_EQUAL_UINT32(2u, stats.invocations);
    TEST_ASSERT_EQUAL_UINT32(10u, stats.last_cycles);
    TEST_ASSERT_EQUAL_UINT32(512u, stats.max_cycles);
    TEST_ASSERT_EQUAL_UINT32(522u, stats.total_cycles);
    TEST_ASSERT_EQUAL_UINT32(512u, stats.max_us);
    TEST_ASSERT_EQUAL_UINT32(0u, stats.budget_violations);

    nd_rt_cycle_record(&stats, 1000u, 1100u, 1000000u, 50u);
    TEST_ASSERT_EQUAL_UINT32(3u, stats.invocations);
    TEST_ASSERT_EQUAL_UINT32(622u, stats.total_cycles);
    TEST_ASSERT_EQUAL_UINT32(100u, stats.last_cycles);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.budget_violations);
    TEST_ASSERT_EQUAL_UINT32(512u, stats.max_us);
}

static void test_critical_section_budget_and_unpaired_protection(void)
{
    nd_rt_crit_stats_t stats;
    nd_rt_crit_stats_init(&stats);
    TEST_ASSERT_EQUAL_UINT8(0u, stats.hw_backed);
    nd_rt_crit_exit(&stats, 100u, 1000000u, 10u);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.unbalanced);
    TEST_ASSERT_EQUAL_UINT32(0u, stats.invocations);

    nd_rt_crit_enter(&stats, 0xFFFFFFF0u);
    nd_rt_crit_enter(&stats, 0xFFFFFFF5u);
    TEST_ASSERT_EQUAL_UINT32(2u, stats.unbalanced);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.enters);
    TEST_ASSERT_EQUAL_UINT8(1u, stats.active);

    nd_rt_crit_exit(&stats, 0x00000010u, 1000000u, 10u);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.exits);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.invocations);
    TEST_ASSERT_EQUAL_UINT32(32u, stats.last_cycles);
    TEST_ASSERT_EQUAL_UINT32(32u, stats.last_us);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.budget_violations);
    TEST_ASSERT_EQUAL_UINT32(32u, stats.max_us);
    TEST_ASSERT_EQUAL_UINT8(0u, stats.active);

    nd_rt_crit_exit(&stats, 100u, 1000000u, 10u);
    TEST_ASSERT_EQUAL_UINT32(3u, stats.unbalanced);
}

static void test_sample_block_ring_pingpong_and_full_policies(void)
{
    nd_sample_block_storage_t storage;
    TEST_ASSERT_NULL(nd_sample_block_init(&storage, 0u,
                                          ND_SAMPLE_BLOCK_DROP_NEW));
    TEST_ASSERT_NULL(nd_sample_block_init(&storage, 17u,
                                          ND_SAMPLE_BLOCK_DROP_NEW));
    nd_sample_block_ring_t *ring =
        nd_sample_block_init(&storage, 4u, ND_SAMPLE_BLOCK_DROP_NEW);
    TEST_ASSERT_NOT_NULL(ring);
    nd_sample_block_desc_t desc;
    for (uint32_t index = 1u; index <= 4u; index++) {
        desc = make_desc(index, 0x20000000u + (index & 1u) * 0x1000u,
                         100u * index);
        TEST_ASSERT_EQUAL_INT(1, nd_sample_block_isr_submit(ring, &desc));
    }
    nd_sample_block_stats_t stats;
    TEST_ASSERT_EQUAL_INT(0, nd_sample_block_stats(ring, &stats));
    TEST_ASSERT_EQUAL_UINT32(4u, stats.capacity);
    TEST_ASSERT_EQUAL_UINT32(4u, stats.current);
    TEST_ASSERT_EQUAL_UINT32(4u, stats.high_watermark);
    TEST_ASSERT_EQUAL_UINT32(4u, stats.rx);
    TEST_ASSERT_EQUAL_UINT32(0u, stats.dropped);

    desc = make_desc(5u, 0x20001000u, 500u);
    TEST_ASSERT_EQUAL_INT(0, nd_sample_block_isr_submit(ring, &desc));
    TEST_ASSERT_EQUAL_INT(0, nd_sample_block_stats(ring, &stats));
    TEST_ASSERT_EQUAL_UINT32(5u, stats.rx);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.dropped);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.deadline_miss_count);
    TEST_ASSERT_EQUAL_UINT32(4u, stats.current);

    for (uint32_t index = 1u; index <= 4u; index++) {
        TEST_ASSERT_EQUAL_INT(1, nd_sample_block_consumer_take(ring, &desc));
        TEST_ASSERT_EQUAL_UINT32(index, desc.seq);
    }
    TEST_ASSERT_EQUAL_INT(0, nd_sample_block_consumer_take(ring, &desc));

    nd_sample_block_storage_t old_storage;
    nd_sample_block_ring_t *old_ring =
        nd_sample_block_init(&old_storage, 3u, ND_SAMPLE_BLOCK_DROP_OLD);
    TEST_ASSERT_NOT_NULL(old_ring);
    for (uint32_t index = 1u; index <= 3u; index++) {
        desc = make_desc(index, 0x20002000u, index);
        TEST_ASSERT_EQUAL_INT(1, nd_sample_block_isr_submit(old_ring, &desc));
    }
    desc = make_desc(4u, 0x20002000u, 4u);
    TEST_ASSERT_EQUAL_INT(1, nd_sample_block_isr_submit(old_ring, &desc));
    TEST_ASSERT_EQUAL_INT(0, nd_sample_block_stats(old_ring, &stats));
    TEST_ASSERT_EQUAL_UINT32(1u, stats.dropped);
    TEST_ASSERT_EQUAL_UINT32(1u, stats.deadline_miss_count);
    TEST_ASSERT_EQUAL_UINT32(3u, stats.current);
    TEST_ASSERT_EQUAL_UINT32(3u, stats.high_watermark);
    for (uint32_t index = 2u; index <= 4u; index++) {
        TEST_ASSERT_EQUAL_INT(1,
                              nd_sample_block_consumer_take(old_ring, &desc));
        TEST_ASSERT_EQUAL_UINT32(index, desc.seq);
    }
}

static void test_amp_pod_encode_decode_and_rejection(void)
{
    nd_sample_block_desc_t in = make_desc(0x01020304u, 0x11223344u,
                                          0xA1B2C3D4u);
    in.sample_count = 0x1234u;
    in.sample_rate_hz = 0x5678u;
    in.channel_id = 0x9Au;
    in.flags = 0xBCu;
    in.reserved = 0xDEF0u;
    uint8_t pod[ND_SAMPLE_BLOCK_DESC_BYTES];
    TEST_ASSERT_EQUAL_INT(0, nd_sample_block_encode_pod(&in, pod,
                                                        sizeof(pod)));
    TEST_ASSERT_EQUAL_UINT8(0x04u, pod[0]);
    TEST_ASSERT_EQUAL_UINT8(0x01u, pod[3]);
    TEST_ASSERT_EQUAL_UINT8(0x34u, pod[12]);
    TEST_ASSERT_EQUAL_UINT8(0x12u, pod[13]);
    TEST_ASSERT_EQUAL_UINT8(0x9Au, pod[16]);
    TEST_ASSERT_EQUAL_UINT8(0xF0u, pod[18]);
    TEST_ASSERT_EQUAL_UINT8(0xDEu, pod[19]);

    nd_sample_block_desc_t out;
    memset(&out, 0, sizeof(out));
    TEST_ASSERT_EQUAL_INT(0, nd_sample_block_decode_pod(pod, sizeof(pod),
                                                        &out));
    TEST_ASSERT_EQUAL_UINT32(in.seq, out.seq);
    TEST_ASSERT_EQUAL_UINT32(in.timestamp_us, out.timestamp_us);
    TEST_ASSERT_EQUAL_UINT32(in.buffer_addr, out.buffer_addr);
    TEST_ASSERT_EQUAL_UINT16(in.sample_count, out.sample_count);
    TEST_ASSERT_EQUAL_UINT16(in.sample_rate_hz, out.sample_rate_hz);
    TEST_ASSERT_EQUAL_UINT8(in.channel_id, out.channel_id);
    TEST_ASSERT_EQUAL_UINT8(in.flags, out.flags);
    TEST_ASSERT_EQUAL_UINT16(in.reserved, out.reserved);

    TEST_ASSERT_EQUAL_INT(-1, nd_sample_block_encode_pod(NULL, pod,
                                                         sizeof(pod)));
    TEST_ASSERT_EQUAL_INT(-1, nd_sample_block_encode_pod(&in, NULL,
                                                         sizeof(pod)));
    TEST_ASSERT_EQUAL_INT(-1, nd_sample_block_encode_pod(&in, pod, 19u));
    TEST_ASSERT_EQUAL_INT(-1, nd_sample_block_decode_pod(NULL, sizeof(pod),
                                                         &out));
    TEST_ASSERT_EQUAL_INT(-1, nd_sample_block_decode_pod(pod, sizeof(pod),
                                                         NULL));
    TEST_ASSERT_EQUAL_INT(-1, nd_sample_block_decode_pod(pod, 19u, &out));
}

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_cycle_wrap_and_hw_backed_honesty);
    RUN_TEST(test_critical_section_budget_and_unpaired_protection);
    RUN_TEST(test_sample_block_ring_pingpong_and_full_policies);
    RUN_TEST(test_amp_pod_encode_decode_and_rejection);
    return UNITY_END();
}
