#include "domains/telemetry/events/power_failure.h"

#include <string.h>

struct nd_power_failure_state {
    uint16_t threshold_seconds;
    uint16_t count;
    uint16_t long_count;
    uint32_t last_duration;
    uint8_t active;
    nd_datetime_t off_time;
};

_Static_assert(sizeof(struct nd_power_failure_state)
                   <= ND_POWER_FAILURE_STATE_STORAGE_BYTES,
               "nd_power_failure_state_storage_t is too small");
_Static_assert(_Alignof(struct nd_power_failure_state)
                   <= _Alignof(nd_power_failure_state_storage_t),
               "nd_power_failure_state_storage_t is under-aligned");

_Static_assert(sizeof(struct nd_power_failure_state) == sizeof(nd_power_failure_state_view_t),
               "view layout differs from the state");

void nd_power_failure_state_get(const nd_power_failure_state_t *state, nd_power_failure_state_view_t *view)
{
    memcpy(view, state, sizeof(*view));
}

void nd_power_failure_state_set(nd_power_failure_state_t *state, const nd_power_failure_state_view_t *view)
{
    memcpy(state, view, sizeof(*view));
}

void nd_power_failure_init(nd_power_failure_state_t *state,
                           uint16_t threshold_seconds)
{
    if (state != NULL) {
        memset(state, 0, sizeof(*state));
        state->threshold_seconds = threshold_seconds;
    }
}

int nd_power_failure_off(nd_power_failure_state_t *state,
                         const nd_datetime_t *now)
{
    if (state == NULL || now == NULL) {
        return -1;
    }
    if (!state->active) {
        state->off_time = *now;
        state->active = 1;
    }
    return 0;
}

/* Wall-clock seconds in 64 bits: the uint32 minute count overflows across a
 * century/day boundary and the int32 subtraction then wraps. */
static __attribute__((noinline)) uint64_t wall_seconds(const nd_datetime_t *datetime)
{
    return (uint64_t)nd_calendar_total_day(datetime->day, datetime->month,
                                           datetime->year) * 86400u
           + (uint64_t)datetime->hour * 3600u
           + (uint64_t)datetime->minute * 60u + datetime->second;
}

uint32_t nd_power_failure_on(nd_power_failure_state_t *state,
                             const nd_datetime_t *now)
{
    if (state == NULL || now == NULL || !state->active) {
        return 0;
    }
    uint64_t on_seconds = wall_seconds(now);
    uint64_t off_seconds = wall_seconds(&state->off_time);
    uint64_t delta = on_seconds > off_seconds ? on_seconds - off_seconds : 0u;
    uint32_t duration = delta > UINT32_MAX ? UINT32_MAX : (uint32_t)delta;
    state->last_duration = duration;
    if (state->count < 0xFFFF) {
        state->count++;
    }
    if (duration >= state->threshold_seconds && state->long_count < 0xFFFF) {
        state->long_count++;
    }
    state->active = 0;
    return duration;
}
