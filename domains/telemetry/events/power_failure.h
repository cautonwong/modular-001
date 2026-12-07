#ifndef ND_DOMAIN_EVENTS_POWER_FAILURE_H
#define ND_DOMAIN_EVENTS_POWER_FAILURE_H

#include <stdint.h>

#include "domains/common/calendar.h"

typedef struct nd_power_failure_state nd_power_failure_state_t;

#define ND_POWER_FAILURE_STATE_STORAGE_BYTES 24u
typedef union {
    uint8_t bytes[ND_POWER_FAILURE_STATE_STORAGE_BYTES];
    uint32_t align;
} nd_power_failure_state_storage_t;

static inline nd_power_failure_state_t *
nd_power_failure_state_of(nd_power_failure_state_storage_t *storage)
{
    return (nd_power_failure_state_t *)(void *)storage;
}

static inline const nd_power_failure_state_t *
nd_power_failure_state_of_const(const nd_power_failure_state_storage_t *storage)
{
    return (const nd_power_failure_state_t *)(const void *)storage;
}

typedef struct {
    uint16_t threshold_seconds;
    uint16_t count;
    uint16_t long_count;
    uint32_t last_duration;
    uint8_t active;
    nd_datetime_t off_time;
} nd_power_failure_state_view_t;

void nd_power_failure_state_get(const nd_power_failure_state_t *state,
                                nd_power_failure_state_view_t *view);
void nd_power_failure_state_set(nd_power_failure_state_t *state,
                                const nd_power_failure_state_view_t *view);

void nd_power_failure_init(nd_power_failure_state_t *state,
                           uint16_t threshold_seconds);

/* Records the supply loss; a second call while active keeps the first time. */
int nd_power_failure_off(nd_power_failure_state_t *state,
                         const nd_datetime_t *now);

/* Records the supply return; returns the outage duration in seconds. */
uint32_t nd_power_failure_on(nd_power_failure_state_t *state,
                             const nd_datetime_t *now);

#endif
