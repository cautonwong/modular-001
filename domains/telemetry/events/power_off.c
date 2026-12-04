#include "domains/telemetry/events/power_off.h"

#include "domains/telemetry/events/state_defs.inc"

#include <string.h>

struct nd_power_off_state {
    struct nd_event_duration debounce;
    uint32_t accumulated_seconds;
    uint32_t accumulated_low_power_seconds;
};

_Static_assert(sizeof(struct nd_power_off_state)
                   <= ND_POWER_OFF_STATE_STORAGE_BYTES,
               "nd_power_off_state_storage_t is too small");
_Static_assert(_Alignof(struct nd_power_off_state)
                   <= _Alignof(nd_power_off_state_storage_t),
               "nd_power_off_state_storage_t is under-aligned");

_Static_assert(sizeof(struct nd_power_off_state) == sizeof(nd_power_off_state_view_t),
               "view layout differs from the state");

void nd_power_off_state_get(const nd_power_off_state_t *state, nd_power_off_state_view_t *view)
{
    memcpy(view, state, sizeof(*view));
}

void nd_power_off_state_set(nd_power_off_state_t *state, const nd_power_off_state_view_t *view)
{
    memcpy(state, view, sizeof(*view));
}

nd_event_transition_t nd_power_off_step(nd_power_off_state_t *state,
                                        const nd_power_off_rule_t *rule,
                                        const uint32_t *phase_voltages,
                                        uint8_t phase_count, uint32_t threshold,
                                        uint8_t low_power)
{
    uint8_t condition = phase_count != 0;
    for (uint8_t phase = 0; phase < phase_count; phase++) {
        if (phase_voltages[phase] >= threshold) {
            condition = 0;
            break;
        }
    }

    nd_event_transition_t transition =
        nd_event_duration_step(&state->debounce, rule->debounce_seconds, condition);

    if (state->debounce.active) {
        if (low_power) {
            state->accumulated_low_power_seconds++;
        } else {
            state->accumulated_seconds++;
        }
    }
    return transition;
}
