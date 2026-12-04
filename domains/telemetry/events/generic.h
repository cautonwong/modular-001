#ifndef ND_DOMAIN_EVENTS_GENERIC_H
#define ND_DOMAIN_EVENTS_GENERIC_H

#include <stdint.h>

#include "domains/telemetry/events/duration.h"

/* For events whose condition is already a single boolean. */
typedef struct nd_generic_event_state nd_generic_event_state_t;

#define ND_GENERIC_EVENT_STATE_STORAGE_BYTES 8u
typedef union {
    uint8_t bytes[ND_GENERIC_EVENT_STATE_STORAGE_BYTES];
    uint32_t align;
} nd_generic_event_state_storage_t;

static inline nd_generic_event_state_t *
nd_generic_event_state_of(nd_generic_event_state_storage_t *storage)
{
    return (nd_generic_event_state_t *)(void *)storage;
}

static inline const nd_generic_event_state_t *
nd_generic_event_state_of_const(
    const nd_generic_event_state_storage_t *storage)
{
    return (const nd_generic_event_state_t *)(const void *)storage;
}

typedef struct {
    uint8_t duration;
    uint8_t active;
    uint32_t accumulated_seconds;
} nd_generic_event_view_t;

void nd_generic_event_get(const nd_generic_event_state_t *state,
                          nd_generic_event_view_t *view);
void nd_generic_event_set(nd_generic_event_state_t *state,
                          const nd_generic_event_view_t *view);

nd_event_transition_t nd_generic_event_step(nd_generic_event_state_t *state,
                                            uint8_t debounce_seconds,
                                            uint8_t condition);

#endif
