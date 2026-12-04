#ifndef ND_DOMAIN_EVENTS_COVER_OPEN_H
#define ND_DOMAIN_EVENTS_COVER_OPEN_H

#include <stdint.h>

#include "domains/telemetry/events/duration.h"

typedef struct {
    uint8_t debounce_seconds;
} nd_cover_open_rule_t;

typedef struct nd_cover_open_state nd_cover_open_state_t;

#define ND_COVER_OPEN_STATE_STORAGE_BYTES 12u
typedef union {
    uint8_t bytes[ND_COVER_OPEN_STATE_STORAGE_BYTES];
    uint32_t align;
} nd_cover_open_state_storage_t;

static inline nd_cover_open_state_t *
nd_cover_open_state_of(nd_cover_open_state_storage_t *storage)
{
    return (nd_cover_open_state_t *)(void *)storage;
}

static inline const nd_cover_open_state_t *
nd_cover_open_state_of_const(const nd_cover_open_state_storage_t *storage)
{
    return (const nd_cover_open_state_t *)(const void *)storage;
}

typedef struct {
    uint8_t duration;
    uint8_t active;
    uint32_t accumulated_seconds;
    uint32_t accumulated_low_power_seconds;
} nd_cover_open_state_view_t;

void nd_cover_open_state_get(const nd_cover_open_state_t *state,
                             nd_cover_open_state_view_t *view);
void nd_cover_open_state_set(nd_cover_open_state_t *state,
                             const nd_cover_open_state_view_t *view);

nd_event_transition_t nd_cover_open_step(nd_cover_open_state_t *state,
                                         const nd_cover_open_rule_t *rule,
                                         uint8_t cover_open, uint8_t low_power);

#endif
