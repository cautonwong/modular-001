#ifndef ND_DOMAIN_EVENTS_SWITCH_ERR_H
#define ND_DOMAIN_EVENTS_SWITCH_ERR_H

#include <stdint.h>

#include "domains/telemetry/events/generic.h"

/*
 * Switch-error event. While the caller holds the event open, an active
 * condition keeps accumulating seconds without advancing the debounce state.
 */
typedef struct nd_switch_err_state nd_switch_err_state_t;

#define ND_SWITCH_ERR_STATE_STORAGE_BYTES 8u
typedef union {
    uint8_t bytes[ND_SWITCH_ERR_STATE_STORAGE_BYTES];
    uint32_t align;
} nd_switch_err_state_storage_t;

static inline nd_switch_err_state_t *
nd_switch_err_state_of(nd_switch_err_state_storage_t *storage)
{
    return (nd_switch_err_state_t *)(void *)storage;
}

static inline const nd_switch_err_state_t *
nd_switch_err_state_of_const(const nd_switch_err_state_storage_t *storage)
{
    return (const nd_switch_err_state_t *)(const void *)storage;
}

typedef struct {
    uint8_t duration;
    uint8_t active;
    uint32_t accumulated_seconds;
} nd_switch_err_state_view_t;

void nd_switch_err_state_get(const nd_switch_err_state_t *state,
                             nd_switch_err_state_view_t *view);
void nd_switch_err_state_set(nd_switch_err_state_t *state,
                             const nd_switch_err_state_view_t *view);

nd_event_transition_t nd_switch_err_step(nd_switch_err_state_t *state,
                                         uint8_t debounce_seconds,
                                         uint8_t error, uint8_t hold);

#endif
