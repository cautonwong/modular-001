#include "domains/telemetry/events/cover_open.h"

#include "domains/telemetry/events/state_defs.inc"

#include <string.h>

struct nd_cover_open_state {
    struct nd_event_duration debounce;
    uint32_t accumulated_seconds;
    uint32_t accumulated_low_power_seconds;
};

_Static_assert(sizeof(struct nd_cover_open_state)
                   <= ND_COVER_OPEN_STATE_STORAGE_BYTES,
               "nd_cover_open_state_storage_t is too small");
_Static_assert(_Alignof(struct nd_cover_open_state)
                   <= _Alignof(nd_cover_open_state_storage_t),
               "nd_cover_open_state_storage_t is under-aligned");

_Static_assert(sizeof(struct nd_cover_open_state) == sizeof(nd_cover_open_state_view_t),
               "view layout differs from the state");

void nd_cover_open_state_get(const nd_cover_open_state_t *state, nd_cover_open_state_view_t *view)
{
    memcpy(view, state, sizeof(*view));
}

void nd_cover_open_state_set(nd_cover_open_state_t *state, const nd_cover_open_state_view_t *view)
{
    memcpy(state, view, sizeof(*view));
}

nd_event_transition_t nd_cover_open_step(nd_cover_open_state_t *state,
                                         const nd_cover_open_rule_t *rule,
                                         uint8_t cover_open, uint8_t low_power)
{
    nd_event_transition_t transition =
        nd_event_duration_step(&state->debounce, rule->debounce_seconds, cover_open);

    if (state->debounce.active) {
        if (low_power) {
            state->accumulated_low_power_seconds++;
        } else {
            state->accumulated_seconds++;
        }
    }
    return transition;
}
