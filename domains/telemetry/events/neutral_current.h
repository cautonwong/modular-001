#ifndef ND_DOMAIN_EVENTS_NEUTRAL_CURRENT_H
#define ND_DOMAIN_EVENTS_NEUTRAL_CURRENT_H

#include <stdint.h>

#include "domains/telemetry/events/duration.h"

typedef struct {
    uint32_t minimum_current; /* below this on both lines the event is disabled */
    uint32_t rate_threshold;  /* difference as a ratio of 10000 */
    uint8_t debounce_seconds;
} nd_neutral_current_rule_t;

typedef struct nd_neutral_current_state nd_neutral_current_state_t;

#define ND_NEUTRAL_CURRENT_STATE_STORAGE_BYTES 8u
typedef union {
    uint8_t bytes[ND_NEUTRAL_CURRENT_STATE_STORAGE_BYTES];
    uint32_t align;
} nd_neutral_current_state_storage_t;

static inline nd_neutral_current_state_t *
nd_neutral_current_state_of(nd_neutral_current_state_storage_t *storage)
{
    return (nd_neutral_current_state_t *)(void *)storage;
}

static inline const nd_neutral_current_state_t *
nd_neutral_current_state_of_const(
    const nd_neutral_current_state_storage_t *storage)
{
    return (const nd_neutral_current_state_t *)(const void *)storage;
}

typedef struct {
    uint8_t duration;
    uint8_t active;
    uint32_t accumulated_seconds;
} nd_neutral_current_state_view_t;

void nd_neutral_current_state_get(const nd_neutral_current_state_t *state,
                                  nd_neutral_current_state_view_t *view);
void nd_neutral_current_state_set(nd_neutral_current_state_t *state,
                                  const nd_neutral_current_state_view_t *view);

nd_event_transition_t nd_neutral_current_step(nd_neutral_current_state_t *state,
                                              const nd_neutral_current_rule_t *rule,
                                              int32_t phase_current,
                                              int32_t neutral_current);

#endif
