/*
 * Bounded proof for the sample block ring and cycle timing accounting:
 * ring indices stay in bounds, current/high_watermark never exceed capacity,
 * a full ring always increments dropped and deadline_miss_count visibly,
 * and 32-bit cycle wrap subtraction is exact without overflow.
 */
#include <stddef.h>
#include <stdint.h>

#include "components/core/rt_timing/nd_rt_timing.c"
#include "components/core/sample_block/nd_sample_block.c"

static void check_drop_new_ring(void)
{
    nd_sample_block_storage_t storage;
    nd_sample_block_desc_t desc = {0};
    nd_sample_block_stats_t stats;
    nd_sample_block_ring_t *ring =
        nd_sample_block_init(&storage, 4u, ND_SAMPLE_BLOCK_DROP_NEW);
    __CPROVER_assert(ring != NULL, "drop-new ring initializes");
    __CPROVER_assert(nd_sample_block_init(&storage, 0u,
                                          ND_SAMPLE_BLOCK_DROP_NEW) == NULL,
                     "zero capacity is rejected");
    __CPROVER_assert(nd_sample_block_init(&storage, 17u,
                                          ND_SAMPLE_BLOCK_DROP_NEW) == NULL,
                     "capacity above 16 is rejected");
    for (uint32_t index = 0u; index < 4u; index++) {
        desc.seq = index;
        __CPROVER_assert(nd_sample_block_isr_submit(ring, &desc) == 1,
                         "push succeeds below capacity");
        __CPROVER_assert(nd_sample_block_stats(ring, &stats) == 0,
                         "stats snapshot succeeds");
        __CPROVER_assert(stats.current <= stats.capacity,
                         "current stays inside capacity");
        __CPROVER_assert(stats.high_watermark <= stats.capacity,
                         "watermark stays inside capacity");
    }
    __CPROVER_assert(nd_sample_block_stats(ring, &stats) == 0,
                     "full stats snapshot succeeds");
    __CPROVER_assert(stats.current == 4u, "ring reaches capacity");
    __CPROVER_assert(stats.high_watermark == 4u, "watermark equals depth");
    uint32_t dropped_before = stats.dropped;
    uint32_t miss_before = stats.deadline_miss_count;
    desc.seq = 99u;
    __CPROVER_assert(nd_sample_block_isr_submit(ring, &desc) == 0,
                     "full drop-new rejects extra sample");
    __CPROVER_assert(nd_sample_block_stats(ring, &stats) == 0,
                     "post-drop stats snapshot succeeds");
    __CPROVER_assert(stats.dropped == dropped_before + 1u,
                     "full ring increments dropped");
    __CPROVER_assert(stats.deadline_miss_count == miss_before + 1u,
                     "full ring increments deadline miss count");
    __CPROVER_assert(stats.current <= stats.capacity,
                     "reject keeps current in bounds");
    __CPROVER_assert(stats.high_watermark <= stats.capacity,
                     "reject keeps watermark in bounds");
    for (uint32_t index = 0u; index < 4u; index++) {
        __CPROVER_assert(nd_sample_block_consumer_take(ring, &desc) == 1,
                         "pop succeeds for each queued block");
        __CPROVER_assert(desc.seq == index, "FIFO order is preserved");
    }
    __CPROVER_assert(nd_sample_block_consumer_take(ring, &desc) == 0,
                     "empty ring reports no block");
}

static void check_drop_old_ring(void)
{
    nd_sample_block_storage_t storage;
    nd_sample_block_desc_t desc = {0};
    nd_sample_block_stats_t stats;
    nd_sample_block_ring_t *ring =
        nd_sample_block_init(&storage, 2u, ND_SAMPLE_BLOCK_DROP_OLD);
    __CPROVER_assert(ring != NULL, "drop-old ring initializes");
    desc.seq = 1u;
    __CPROVER_assert(nd_sample_block_isr_submit(ring, &desc) == 1,
                     "first drop-old sample enqueues");
    desc.seq = 2u;
    __CPROVER_assert(nd_sample_block_isr_submit(ring, &desc) == 1,
                     "second drop-old sample enqueues");
    desc.seq = 3u;
    __CPROVER_assert(nd_sample_block_isr_submit(ring, &desc) == 1,
                     "full drop-old reclaims oldest and enqueues");
    __CPROVER_assert(nd_sample_block_stats(ring, &stats) == 0,
                     "drop-old stats snapshot succeeds");
    __CPROVER_assert(stats.current <= stats.capacity,
                     "drop-old current stays in bounds");
    __CPROVER_assert(stats.high_watermark <= stats.capacity,
                     "drop-old watermark stays in bounds");
    __CPROVER_assert(stats.dropped == 1u, "drop-old counts dropped oldest");
    __CPROVER_assert(stats.deadline_miss_count == 1u,
                     "drop-old counts deadline miss");
    __CPROVER_assert(nd_sample_block_consumer_take(ring, &desc) == 1,
                     "drop-old first surviving sample");
    __CPROVER_assert(desc.seq == 2u, "oldest sample was reclaimed");
    __CPROVER_assert(nd_sample_block_consumer_take(ring, &desc) == 1,
                     "drop-old newest sample");
    __CPROVER_assert(desc.seq == 3u, "new sample preserved");
}

static void check_cycle_wrap_and_critical_section(void)
{
    nd_rt_cycle_stats_t cycle;
    nd_rt_crit_stats_t crit;
    nd_rt_cycle_stats_init(&cycle);
    __CPROVER_assert(cycle.hw_backed == (uint8_t)ND_CYCLE_COUNTER_HW_SUPPORTED,
                     "hw_backed mirrors compile-time hardware support");
    nd_rt_cycle_record(&cycle, 0xFFFFFF00u, 0x00000100u, 1000000u, 500u);
    __CPROVER_assert(cycle.last_cycles == 512u,
                     "32-bit cycle wrap subtraction yields 512 cycles");
    __CPROVER_assert(cycle.max_cycles == 512u,
                     "max_cycles records wrapped delta");
    __CPROVER_assert(cycle.max_us == 512u,
                     "max_us converts wrapped delta at 1 MHz");
    __CPROVER_assert(cycle.total_cycles == 512u,
                     "total_cycles records wrapped delta");
    __CPROVER_assert(cycle.invocations == 1u,
                     "cycle invocation counted");
    __CPROVER_assert(cycle.budget_violations == 1u,
                     "cycle record over budget increments violations");
    nd_rt_cycle_record(&cycle, 0xFFFFFFFFu, 0x00000000u, 1000000u, 0u);
    __CPROVER_assert(cycle.last_cycles == 1u,
                     "one-cycle wrap across UINT32_MAX is exact");
    __CPROVER_assert(cycle.total_cycles == 513u,
                     "total_cycles accumulates wrapped deltas");
    __CPROVER_assert(cycle.budget_violations == 1u,
                     "budget_us zero disables further budget violations");

    nd_rt_crit_stats_init(&crit);
    nd_rt_crit_exit(&crit, 100u, 1000000u, 10u);
    __CPROVER_assert(crit.unbalanced == 1u,
                     "unpaired exit increments unbalanced");
    __CPROVER_assert(crit.invocations == 0u,
                     "unpaired exit does not record duration");
    nd_rt_crit_enter(&crit, 0xFFFFFFF0u);
    nd_rt_crit_enter(&crit, 0xFFFFFFF5u);
    __CPROVER_assert(crit.unbalanced == 2u,
                     "nested enter is counted as unbalanced");
    __CPROVER_assert(crit.active == 1u,
                     "nested enter keeps original active section");
    nd_rt_crit_exit(&crit, 0x00000010u, 1000000u, 10u);
    __CPROVER_assert(crit.last_cycles == 32u,
                     "critical section wrap delta is 32 cycles");
    __CPROVER_assert(crit.last_us == 32u,
                     "critical section converts to 32 us");
    __CPROVER_assert(crit.budget_violations == 1u,
                     "over-budget critical section is counted");
    __CPROVER_assert(crit.active == 0u,
                     "paired exit closes critical section");
}

int main(void)
{
    check_drop_new_ring();
    check_drop_old_ring();
    check_cycle_wrap_and_critical_section();
    return 0;
}
