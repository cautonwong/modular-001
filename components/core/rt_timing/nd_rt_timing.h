#ifndef ND_CORE_RT_TIMING_ND_RT_TIMING_H
#define ND_CORE_RT_TIMING_ND_RT_TIMING_H

#include <stdint.h>

#include "components/core/rt_timing/nd_cycle_counter.h"

/*
 * Pure accounting for CPU cycles and interrupt-disabled critical sections.
 * Callers own the fixed stats objects; no heap, mutable globals or callbacks.
 * hw_backed mirrors ND_CYCLE_COUNTER_HW_SUPPORTED so host/M0 runs stay
 * visibly unbacked rather than pretending to be silicon DWT evidence.
 */
typedef struct {
    uint32_t invocations;
    uint32_t max_cycles;
    uint32_t max_us;
    uint32_t total_cycles;
    uint32_t budget_violations;
    uint32_t last_cycles;
    uint8_t hw_backed;
} nd_rt_cycle_stats_t;

typedef struct {
    uint32_t enters;
    uint32_t exits;
    uint32_t invocations;
    uint32_t max_cycles;
    uint32_t max_us;
    uint32_t total_cycles;
    uint32_t budget_violations;
    uint32_t last_cycles;
    uint32_t last_us;
    uint32_t unbalanced;
    uint32_t entry_cycles;
    uint8_t active;
    uint8_t hw_backed;
} nd_rt_crit_stats_t;

void nd_rt_cycle_stats_init(nd_rt_cycle_stats_t *stats);
void nd_rt_cycle_record(nd_rt_cycle_stats_t *stats, uint32_t start_cycles,
                        uint32_t end_cycles, uint32_t cpu_hz,
                        uint32_t budget_us);
uint32_t nd_rt_cycles_to_us(uint32_t cycles, uint32_t cpu_hz);

void nd_rt_crit_stats_init(nd_rt_crit_stats_t *stats);
void nd_rt_crit_enter(nd_rt_crit_stats_t *stats, uint32_t now_cycles);
void nd_rt_crit_exit(nd_rt_crit_stats_t *stats, uint32_t now_cycles,
                     uint32_t cpu_hz, uint32_t budget_us);

#endif
