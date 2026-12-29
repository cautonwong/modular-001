#ifndef ND_CORE_RT_TIMING_ND_JITTER_HIST_H
#define ND_CORE_RT_TIMING_ND_JITTER_HIST_H

#include <stdint.h>

/*
 * Fixed 8-bucket microsecond jitter histogram for loop-period and
 * critical-section evidence (C59 release-gate jitter histogram). Buckets are
 * <=10, <=25, <=50, <=100, <=200, <=500, <=1000 and >1000 us. Each sample
 * lands in exactly one bucket. Callers own the fixed 52-byte POD object: no
 * heap, no mutable globals, no floating point and no indirect calls.
 */
#define ND_JITTER_HIST_BUCKETS 8u
#define ND_JITTER_HIST_BYTES 52u

typedef struct {
    uint32_t samples;
    uint32_t min_us;
    uint32_t max_us;
    uint32_t over_budget_count;
    uint32_t budget_us;
    uint32_t bucket_counts[ND_JITTER_HIST_BUCKETS];
} nd_jitter_hist_t;

_Static_assert(sizeof(nd_jitter_hist_t) == ND_JITTER_HIST_BYTES,
               "nd_jitter_hist_t must stay 52 bytes with no padding");

void nd_jitter_hist_init(nd_jitter_hist_t *hist);
void nd_jitter_hist_record(nd_jitter_hist_t *hist, uint32_t elapsed_us,
                           uint32_t budget_us);

/*
 * Writes "jitter samples=.. min_us=.. max_us=.. budget_us=..
 * over_budget=.. bins=..,..,.." using integer formatting only. Returns the
 * total length excluding the NUL byte, or -1 for NULL/zero-capacity output.
 * When cap is too small the text is truncated and still NUL-terminated.
 */
int32_t nd_jitter_hist_dump(const nd_jitter_hist_t *hist, char *out,
                            uint32_t cap);

#endif
