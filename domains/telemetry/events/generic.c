#include "domains/telemetry/events/generic.h"

#include "domains/telemetry/events/state_defs.inc"

#include <string.h>

_Static_assert(sizeof(struct nd_generic_event_state)
                   <= ND_GENERIC_EVENT_STATE_STORAGE_BYTES,
               "nd_generic_event_state_storage_t is too small");
_Static_assert(_Alignof(struct nd_generic_event_state)
                   <= _Alignof(nd_generic_event_state_storage_t),
               "nd_generic_event_state_storage_t is under-aligned");

_Static_assert(sizeof(struct nd_generic_event_state)
                   == sizeof(nd_generic_event_view_t),
               "generic event view layout differs from the state");

void nd_generic_event_get(const nd_generic_event_state_t *state,
                          nd_generic_event_view_t *view)
{
    memcpy(view, state, sizeof(*view));
}

void nd_generic_event_set(nd_generic_event_state_t *state,
                          const nd_generic_event_view_t *view)
{
    memcpy(state, view, sizeof(*view));
}

nd_event_transition_t nd_generic_event_step(nd_generic_event_state_t *state,
                                            uint8_t debounce_seconds,
                                            uint8_t condition)
{
    nd_event_transition_t transition =
        nd_event_duration_step(&state->debounce, debounce_seconds, condition);

    if (state->debounce.active) {
        state->accumulated_seconds++;
    }
    return transition;
}
