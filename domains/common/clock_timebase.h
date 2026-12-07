#ifndef ND_DOMAIN_COMMON_CLOCK_TIMEBASE_H
#define ND_DOMAIN_COMMON_CLOCK_TIMEBASE_H

#include <stdint.h>

/* Monotonic elapsed time from a 32.768 kHz LSE-backed counter (the SoC
 * exposes 24 bits). It is independent of the CPU clock profile and of the
 * wall clock, so a DFS switch or a calendar adjustment cannot move it
 * backward. On an LSE fault the caller switches the source and emits
 * EVT_CLOCK_FAULT; the tick count still never decreases. The engine body is
 * opaque; the caller owns storage. */

#define ND_TIMEBASE_HZ 32768u
#define ND_TIMEBASE_RAW_BITS 24u
#define ND_TIMEBASE_RAW_MASK ((1u << ND_TIMEBASE_RAW_BITS) - 1u)
#define ND_TIMEBASE_STORAGE_SIZE 32u

typedef enum {
    ND_TIMEBASE_SOURCE_LSE = 0,
    ND_TIMEBASE_SOURCE_RC = 1
} nd_timebase_source_t;

typedef union {
    uint64_t align;
    uint8_t bytes[ND_TIMEBASE_STORAGE_SIZE];
} nd_timebase_storage_t;

typedef struct nd_timebase nd_timebase_t;

nd_timebase_t *nd_timebase_init(nd_timebase_storage_t *storage,
                                nd_timebase_source_t source);

/* Returns 1 on the first sample after a source change (the caller posts
 * EVT_CLOCK_FAULT), 0 otherwise. A source change credits no time for the
 * switch itself. */
int nd_timebase_update(nd_timebase_t *timebase, uint32_t raw,
                       nd_timebase_source_t source);

uint64_t nd_timebase_ticks(const nd_timebase_t *timebase);
uint32_t nd_timebase_ms(const nd_timebase_t *timebase);
uint8_t nd_timebase_fault(const nd_timebase_t *timebase);

/* Wall-clock (calendar) adjustments do not touch elapsed time. */
uint64_t nd_timebase_wall_clock_adjust(nd_timebase_t *timebase);

uint64_t nd_timebase_ms_to_ticks(uint32_t milliseconds);
int nd_timebase_deadline(const nd_timebase_t *timebase, uint32_t timeout_ms,
                         uint64_t *deadline);
int nd_timebase_expired(uint64_t now, uint64_t deadline);

#endif
