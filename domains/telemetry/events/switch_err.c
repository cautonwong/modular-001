#include "domains/telemetry/events/switch_err.h"

#include "domains/telemetry/events/state_defs.inc"

#include <string.h>

struct nd_switch_err_state {
    struct nd_generic_event_state event;
};

_Static_assert(sizeof(struct nd_switch_err_state)
                   <= ND_SWITCH_ERR_STATE_STORAGE_BYTES,
               "nd_switch_err_state_storage_t is too small");
_Static_assert(_Alignof(struct nd_switch_err_state)
                   <= _Alignof(nd_switch_err_state_storage_t),
               "nd_switch_err_state_storage_t is under-aligned");

_Static_assert(sizeof(struct nd_switch_err_state) == sizeof(nd_switch_err_state_view_t),
               "view layout differs from the state");

void nd_switch_err_state_get(const nd_switch_err_state_t *state, nd_switch_err_state_view_t *view)
{
    memcpy(view, state, sizeof(*view));
}

void nd_switch_err_state_set(nd_switch_err_state_t *state, const nd_switch_err_state_view_t *view)
{
    memcpy(state, view, sizeof(*view));
}

nd_event_transition_t nd_switch_err_step(nd_switch_err_state_t *state,
                                         uint8_t debounce_seconds,
                                         uint8_t error, uint8_t hold)
{
    if (hold && error) {
        if (state->event.debounce.active) {
            state->event.accumulated_seconds++;
        }
        return ND_EVENT_NONE;
    }
    return nd_generic_event_step(&state->event, debounce_seconds, error);
}
