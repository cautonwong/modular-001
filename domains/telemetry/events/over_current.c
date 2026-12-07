#include "domains/telemetry/events/over_current.h"

#include "domains/telemetry/events/state_defs.inc"

#include <string.h>

struct nd_over_current_state {
    struct nd_event_duration debounce;
    uint32_t accumulated_seconds;
};

_Static_assert(sizeof(struct nd_over_current_state)
                   <= ND_OVER_CURRENT_STATE_STORAGE_BYTES,
               "nd_over_current_state_storage_t is too small");
_Static_assert(_Alignof(struct nd_over_current_state)
                   <= _Alignof(nd_over_current_state_storage_t),
               "nd_over_current_state_storage_t is under-aligned");

_Static_assert(sizeof(struct nd_over_current_state) == sizeof(nd_over_current_state_view_t),
               "view layout differs from the state");

void nd_over_current_state_get(const nd_over_current_state_t *state, nd_over_current_state_view_t *view)
{
    memcpy(view, state, sizeof(*view));
}

void nd_over_current_state_set(nd_over_current_state_t *state, const nd_over_current_state_view_t *view)
{
    memcpy(state, view, sizeof(*view));
}

nd_event_transition_t nd_over_current_step(nd_over_current_state_t *state,
                                           const nd_over_current_rule_t *rule,
                                           int32_t current)
{
    uint8_t condition =
        rule->threshold != 0 && current > (int32_t)rule->threshold;

    nd_event_transition_t transition =
        nd_event_duration_step(&state->debounce, rule->debounce_seconds, condition);

    if (state->debounce.active) {
        state->accumulated_seconds++;
    }
    return transition;
}
