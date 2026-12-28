#include "components/core/rt_timing/nd_rt_timing.h"

#include <stddef.h>
#include <stdint.h>

static uint32_t rt_sat_add_u32(uint32_t value, uint32_t delta)
{
    if (delta > UINT32_MAX - value) {
        return UINT32_MAX;
    }
    return value + delta;
}

/* 32-bit cycle counters wrap; mask the 64-bit difference to the low word. */
static uint32_t rt_wrap_sub_u32(uint32_t lhs, uint32_t rhs)
{
    uint64_t diff = (uint64_t)lhs + 0x100000000ULL - (uint64_t)rhs;
    return (uint32_t)(diff & 0xFFFFFFFFULL);
}

uint32_t nd_rt_cycles_to_us(uint32_t cycles, uint32_t cpu_hz)
{
    uint64_t us;
    if (cpu_hz == 0u) {
        return 0u;
    }
    us = ((uint64_t)cycles * 1000000u) / (uint64_t)cpu_hz;
    if (us > (uint64_t)UINT32_MAX) {
        return UINT32_MAX;
    }
    return (uint32_t)us;
}

void nd_rt_cycle_stats_init(nd_rt_cycle_stats_t *stats)
{
    if (stats == NULL) {
        return;
    }
    stats->invocations = 0u;
    stats->max_cycles = 0u;
    stats->max_us = 0u;
    stats->total_cycles = 0u;
    stats->budget_violations = 0u;
    stats->last_cycles = 0u;
    stats->hw_backed = (uint8_t)ND_CYCLE_COUNTER_HW_SUPPORTED;
}

void nd_rt_cycle_record(nd_rt_cycle_stats_t *stats, uint32_t start_cycles,
                        uint32_t end_cycles, uint32_t cpu_hz,
                        uint32_t budget_us)
{
    uint32_t cycles;
    uint32_t us;
    if (stats == NULL) {
        return;
    }
    cycles = rt_wrap_sub_u32(end_cycles, start_cycles);
    us = nd_rt_cycles_to_us(cycles, cpu_hz);
    stats->invocations = rt_sat_add_u32(stats->invocations, 1u);
    stats->total_cycles = rt_sat_add_u32(stats->total_cycles, cycles);
    stats->last_cycles = cycles;
    if (cycles > stats->max_cycles) {
        stats->max_cycles = cycles;
    }
    if (us > stats->max_us) {
        stats->max_us = us;
    }
    if (budget_us > 0u && us > budget_us) {
        stats->budget_violations =
            rt_sat_add_u32(stats->budget_violations, 1u);
    }
}

void nd_rt_crit_stats_init(nd_rt_crit_stats_t *stats)
{
    if (stats == NULL) {
        return;
    }
    stats->enters = 0u;
    stats->exits = 0u;
    stats->invocations = 0u;
    stats->max_cycles = 0u;
    stats->max_us = 0u;
    stats->total_cycles = 0u;
    stats->budget_violations = 0u;
    stats->last_cycles = 0u;
    stats->last_us = 0u;
    stats->unbalanced = 0u;
    stats->entry_cycles = 0u;
    stats->active = 0u;
    stats->hw_backed = (uint8_t)ND_CYCLE_COUNTER_HW_SUPPORTED;
}

void nd_rt_crit_enter(nd_rt_crit_stats_t *stats, uint32_t now_cycles)
{
    if (stats == NULL) {
        return;
    }
    if (stats->active != 0u) {
        stats->unbalanced = rt_sat_add_u32(stats->unbalanced, 1u);
        return;
    }
    stats->active = 1u;
    stats->entry_cycles = now_cycles;
    stats->enters = rt_sat_add_u32(stats->enters, 1u);
}

void nd_rt_crit_exit(nd_rt_crit_stats_t *stats, uint32_t now_cycles,
                     uint32_t cpu_hz, uint32_t budget_us)
{
    uint32_t cycles;
    uint32_t us;
    if (stats == NULL) {
        return;
    }
    if (stats->active == 0u) {
        stats->unbalanced = rt_sat_add_u32(stats->unbalanced, 1u);
        return;
    }
    cycles = rt_wrap_sub_u32(now_cycles, stats->entry_cycles);
    us = nd_rt_cycles_to_us(cycles, cpu_hz);
    stats->active = 0u;
    stats->exits = rt_sat_add_u32(stats->exits, 1u);
    stats->invocations = rt_sat_add_u32(stats->invocations, 1u);
    stats->total_cycles = rt_sat_add_u32(stats->total_cycles, cycles);
    stats->last_cycles = cycles;
    stats->last_us = us;
    if (cycles > stats->max_cycles) {
        stats->max_cycles = cycles;
    }
    if (us > stats->max_us) {
        stats->max_us = us;
    }
    if (us > budget_us) {
        stats->budget_violations =
            rt_sat_add_u32(stats->budget_violations, 1u);
    }
}
