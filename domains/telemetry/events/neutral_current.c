#include "domains/telemetry/events/neutral_current.h"
#include "domains/common/calendar.h"

#include "domains/telemetry/events/state_defs.inc"

#include <string.h>

struct nd_neutral_current_state {
    struct nd_event_duration debounce;
    uint32_t accumulated_seconds;
};

_Static_assert(sizeof(struct nd_neutral_current_state)
                   <= ND_NEUTRAL_CURRENT_STATE_STORAGE_BYTES,
               "nd_neutral_current_state_storage_t is too small");
_Static_assert(_Alignof(struct nd_neutral_current_state)
                   <= _Alignof(nd_neutral_current_state_storage_t),
               "nd_neutral_current_state_storage_t is under-aligned");

_Static_assert(sizeof(struct nd_neutral_current_state) == sizeof(nd_neutral_current_state_view_t),
               "view layout differs from the state");

void nd_neutral_current_state_get(const nd_neutral_current_state_t *state, nd_neutral_current_state_view_t *view)
{
    memcpy(view, state, sizeof(*view));
}

void nd_neutral_current_state_set(nd_neutral_current_state_t *state, const nd_neutral_current_state_view_t *view)
{
    memcpy(state, view, sizeof(*view));
}

static uint32_t magnitude(int32_t value)
{
    return value < 0 ? (uint32_t)(-(value + 1)) + 1u : (uint32_t)value;
}

nd_event_transition_t nd_neutral_current_step(nd_neutral_current_state_t *state,
                                              const nd_neutral_current_rule_t *rule,
                                              int32_t phase_current,
                                              int32_t neutral_current)
{
    uint32_t phase = magnitude(phase_current);
    uint32_t neutral = magnitude(neutral_current);
    uint32_t larger = phase > neutral ? phase : neutral;
    uint32_t difference = phase > neutral ? phase - neutral : neutral - phase;

    uint8_t invalid = rule->rate_threshold == 0
                      || (phase < rule->minimum_current
                          && neutral < rule->minimum_current);
    uint32_t rate = larger == 0
                        ? 0
                        : (uint32_t)ND_DIV_U64_U32(
                              (uint64_t)difference * 10000u, larger);
    uint8_t condition = !invalid && rate > rule->rate_threshold;

    nd_event_transition_t transition =
        nd_event_duration_step(&state->debounce, rule->debounce_seconds, condition);

    if (state->debounce.active) {
        state->accumulated_seconds++;
    }
    return transition;
}
