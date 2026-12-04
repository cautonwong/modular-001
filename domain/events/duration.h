#ifndef ND_DOMAIN_EVENTS_DURATION_H
#define ND_DOMAIN_EVENTS_DURATION_H

#include <stdint.h>

/*
 * Debounced event state. The caller samples a condition once per second and
 * passes it in. The counter ramps up while the condition holds and down while
 * it clears. A transition is reported once per activation and once per clear.
 */
typedef struct nd_event_duration nd_event_duration_t;

#define ND_EVENT_DURATION_STORAGE_BYTES 2u
typedef union {
    uint8_t bytes[ND_EVENT_DURATION_STORAGE_BYTES];
    uint16_t align;
} nd_event_duration_storage_t;

static inline nd_event_duration_t *
nd_event_duration_of(nd_event_duration_storage_t *storage)
{
    return (nd_event_duration_t *)(void *)storage;
}

static inline const nd_event_duration_t *
nd_event_duration_of_const(const nd_event_duration_storage_t *storage)
{
    return (const nd_event_duration_t *)(const void *)storage;
}

/* Scalar view for the target adapters that persist the debounce state. */
typedef struct {
    uint8_t duration;
    uint8_t active;
} nd_event_duration_view_t;

void nd_event_duration_get(const nd_event_duration_t *state,
                           nd_event_duration_view_t *view);
void nd_event_duration_set(nd_event_duration_t *state,
                           const nd_event_duration_view_t *view);

typedef enum {
    ND_EVENT_NONE = 0,
    ND_EVENT_STARTED = 1,
    ND_EVENT_ENDED = -1
} nd_event_transition_t;

nd_event_transition_t nd_event_duration_step(nd_event_duration_t *state,
                                             uint8_t debounce_seconds,
                                             uint8_t condition);

/* Power-down path: commits the event before the rail collapses, so it starts
 * without waiting for the debounce. Reports STARTED once. */
nd_event_transition_t nd_event_duration_start(nd_event_duration_t *state);

#endif
