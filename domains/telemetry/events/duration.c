#include "domains/telemetry/events/duration.h"

#include "domains/telemetry/events/state_defs.inc"

#include <string.h>

_Static_assert(sizeof(struct nd_event_duration)
                   <= ND_EVENT_DURATION_STORAGE_BYTES,
               "nd_event_duration_storage_t is too small");
_Static_assert(_Alignof(struct nd_event_duration)
                   <= _Alignof(nd_event_duration_storage_t),
               "nd_event_duration_storage_t is under-aligned");

_Static_assert(sizeof(struct nd_event_duration)
                   == sizeof(nd_event_duration_view_t),
               "duration view layout differs from the state");

void nd_event_duration_get(const nd_event_duration_t *state,
                           nd_event_duration_view_t *view)
{
    memcpy(view, state, sizeof(*view));
}

void nd_event_duration_set(nd_event_duration_t *state,
                           const nd_event_duration_view_t *view)
{
    memcpy(state, view, sizeof(*view));
}

nd_event_transition_t nd_event_duration_step(nd_event_duration_t *state,
                                             uint8_t debounce_seconds,
                                             uint8_t condition)
{
    if (condition) {
        if (state->active) {
            state->duration = debounce_seconds;
        }
        if (state->duration < debounce_seconds) {
            state->duration++;
        } else if (!state->active) {
            state->active = 1;
            return ND_EVENT_STARTED;
        }
    } else {
        if (!state->active) {
            state->duration = 0;
        }
        if (state->duration > 0) {
            state->duration--;
        } else if (state->active) {
            state->active = 0;
            return ND_EVENT_ENDED;
        }
    }
    return ND_EVENT_NONE;
}

nd_event_transition_t nd_event_duration_start(nd_event_duration_t *state)
{
    if (state->active) {
        return ND_EVENT_NONE;
    }
    state->active = 1;
    return ND_EVENT_STARTED;
}
