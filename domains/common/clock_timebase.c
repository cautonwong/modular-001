#include "domains/common/clock_timebase.h"
#include "domains/common/calendar.h"

#include <stddef.h>

struct nd_timebase {
    uint64_t ticks;
    uint32_t last_raw;
    uint32_t mask;
    nd_timebase_source_t source;
    uint8_t initialized;
    uint8_t fault;
};

_Static_assert(sizeof(struct nd_timebase) <= sizeof(nd_timebase_storage_t),
               "timebase storage too small");

nd_timebase_t *nd_timebase_init(nd_timebase_storage_t *storage,
                                nd_timebase_source_t source, uint8_t raw_bits)
{
    struct nd_timebase *timebase = (struct nd_timebase *)storage;

    if (storage == NULL || raw_bits < ND_TIMEBASE_RAW_BITS_MIN
        || raw_bits > ND_TIMEBASE_RAW_BITS_MAX) {
        return NULL;
    }
    timebase->ticks = 0u;
    timebase->last_raw = 0u;
    timebase->mask = raw_bits >= 32u
                         ? 0xFFFFFFFFu
                         : (uint32_t)((1u << raw_bits) - 1u);
    timebase->source = source;
    timebase->initialized = 0u;
    timebase->fault = 0u;
    return timebase;
}

int nd_timebase_update(nd_timebase_t *timebase, uint32_t raw,
                       nd_timebase_source_t source)
{
    uint32_t mask;
    uint32_t masked;

    if (timebase == NULL) {
        return 0;
    }
    mask = timebase->mask;
    masked = raw & mask;
    if (timebase->initialized == 0u) {
        timebase->last_raw = masked;
        timebase->source = source;
        timebase->initialized = 1u;
        return 0;
    }
    if (source != timebase->source) {
        timebase->source = source;
        timebase->last_raw = masked;
        timebase->fault = (uint8_t)(source == ND_TIMEBASE_SOURCE_RC);
        return 1;
    }
    timebase->ticks += (uint64_t)((masked - timebase->last_raw) & mask);
    timebase->last_raw = masked;
    return 0;
}

uint64_t nd_timebase_ticks(const nd_timebase_t *timebase)
{
    return timebase != NULL ? timebase->ticks : 0u;
}

uint32_t nd_timebase_ms(const nd_timebase_t *timebase)
{
    if (timebase == NULL) {
        return 0u;
    }
    return (uint32_t)ND_DIV_U64_U32(timebase->ticks * 1000u,
                                    ND_TIMEBASE_HZ);
}

uint8_t nd_timebase_fault(const nd_timebase_t *timebase)
{
    return timebase != NULL ? timebase->fault : 0u;
}

uint64_t nd_timebase_wall_clock_adjust(nd_timebase_t *timebase)
{
    return nd_timebase_ticks(timebase);
}

uint64_t nd_timebase_ms_to_ticks(uint32_t milliseconds)
{
    if (milliseconds == 0u) {
        return 0u;
    }
    return ND_DIV_U64_U32((uint64_t)milliseconds * ND_TIMEBASE_HZ + 999u,
                          1000u);
}

int nd_timebase_deadline(const nd_timebase_t *timebase, uint32_t timeout_ms,
                         uint64_t *deadline)
{
    if (timebase == NULL || deadline == NULL) {
        return -1;
    }
    *deadline = timebase->ticks + nd_timebase_ms_to_ticks(timeout_ms);
    return 0;
}

int nd_timebase_expired(uint64_t now, uint64_t deadline)
{
    return now >= deadline;
}
