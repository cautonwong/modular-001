#include "domains/telemetry/events/power_event.h"

#include <string.h>

struct nd_event_power_resume_state {
    uint32_t power_off_acc;
    uint32_t power_off_low;
    uint32_t cover_open_acc;
    uint32_t cover_open_low;
    uint32_t power_abnormal_acc;
    uint32_t power_abnormal_low;
};

_Static_assert(sizeof(struct nd_event_power_resume_state)
                   <= ND_EVENT_POWER_RESUME_STATE_STORAGE_BYTES,
               "nd_event_power_resume_state_storage_t is too small");
_Static_assert(_Alignof(struct nd_event_power_resume_state)
                   <= _Alignof(nd_event_power_resume_state_storage_t),
               "nd_event_power_resume_state_storage_t is under-aligned");

_Static_assert(sizeof(struct nd_event_power_resume_state) == sizeof(nd_event_power_resume_view_t),
               "view layout differs from the state");

void nd_event_power_resume_get(const nd_event_power_resume_state_t *state, nd_event_power_resume_view_t *view)
{
    memcpy(view, state, sizeof(*view));
}

void nd_event_power_resume_set(nd_event_power_resume_state_t *state, const nd_event_power_resume_view_t *view)
{
    memcpy(state, view, sizeof(*view));
}

void nd_event_power_resume(nd_event_power_resume_state_t *state)
{
    state->power_off_acc += state->power_off_low;
    state->cover_open_acc += state->cover_open_low;
    state->power_abnormal_acc += state->power_abnormal_low;
    state->power_off_low = 0;
    state->cover_open_low = 0;
    state->power_abnormal_low = 0;
}
