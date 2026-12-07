#ifndef ND_DOMAIN_EVENTS_OVER_CURRENT_H
#define ND_DOMAIN_EVENTS_OVER_CURRENT_H

#include <stdint.h>

#include "domains/telemetry/events/duration.h"

typedef struct {
    uint32_t threshold; /* caller applies the legacy /10 scaling */
    uint8_t debounce_seconds;
} nd_over_current_rule_t;

typedef struct nd_over_current_state nd_over_current_state_t;

#define ND_OVER_CURRENT_STATE_STORAGE_BYTES 8u
typedef union {
    uint8_t bytes[ND_OVER_CURRENT_STATE_STORAGE_BYTES];
    uint32_t align;
} nd_over_current_state_storage_t;

static inline nd_over_current_state_t *
nd_over_current_state_of(nd_over_current_state_storage_t *storage)
{
    return (nd_over_current_state_t *)(void *)storage;
}

static inline const nd_over_current_state_t *
nd_over_current_state_of_const(const nd_over_current_state_storage_t *storage)
{
    return (const nd_over_current_state_t *)(const void *)storage;
}

typedef struct {
    uint8_t duration;
    uint8_t active;
    uint32_t accumulated_seconds;
} nd_over_current_state_view_t;

void nd_over_current_state_get(const nd_over_current_state_t *state,
                               nd_over_current_state_view_t *view);
void nd_over_current_state_set(nd_over_current_state_t *state,
                               const nd_over_current_state_view_t *view);

nd_event_transition_t nd_over_current_step(nd_over_current_state_t *state,
                                           const nd_over_current_rule_t *rule,
                                           int32_t current);

#endif
