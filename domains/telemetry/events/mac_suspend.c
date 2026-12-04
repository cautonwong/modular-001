#include "domains/telemetry/events/mac_suspend.h"

#include <string.h>

struct nd_mac_suspend_state {
    uint16_t error_count;
    uint8_t suspended;
    uint8_t suspend_date_set;
    uint8_t suspend_day;
    uint8_t suspend_month;
    uint16_t suspend_year;
    uint8_t last_date_set;
    uint8_t last_day;
    uint8_t last_month;
    uint16_t last_year;
};

_Static_assert(sizeof(struct nd_mac_suspend_state)
                   <= ND_MAC_SUSPEND_STATE_STORAGE_BYTES,
               "nd_mac_suspend_state_storage_t is too small");
_Static_assert(_Alignof(struct nd_mac_suspend_state)
                   <= _Alignof(nd_mac_suspend_state_storage_t),
               "nd_mac_suspend_state_storage_t is under-aligned");

_Static_assert(sizeof(struct nd_mac_suspend_state) == sizeof(nd_mac_suspend_state_view_t),
               "view layout differs from the state");

void nd_mac_suspend_state_get(const nd_mac_suspend_state_t *state, nd_mac_suspend_state_view_t *view)
{
    memcpy(view, state, sizeof(*view));
}

void nd_mac_suspend_state_set(nd_mac_suspend_state_t *state, const nd_mac_suspend_state_view_t *view)
{
    memcpy(state, view, sizeof(*view));
}

static uint8_t same_date(uint8_t day, uint8_t month, uint16_t year,
                         const nd_datetime_t *now)
{
    return (uint8_t)(day == now->day && month == now->month
                     && year == now->year);
}

void nd_mac_suspend_add(nd_mac_suspend_state_t *state, uint16_t limit,
                        const nd_datetime_t *now)
{
    if (state->error_count >= limit) {
        return;
    }
    state->error_count++;
    if (state->error_count == limit) {
        state->suspended = 1;
        state->suspend_date_set = 1;
        state->suspend_day = now->day;
        state->suspend_month = now->month;
        state->suspend_year = now->year;
    }
}

uint8_t nd_mac_suspend_step(nd_mac_suspend_state_t *state, uint16_t limit,
                            const nd_datetime_t *now)
{
    uint8_t midnight = (uint8_t)(now->hour == 0 && now->minute == 0
                                 && now->second == 0);
    uint8_t day_changed =
        state->last_date_set
        && !same_date(state->last_day, state->last_month, state->last_year,
                      now);
    uint8_t suspend_date_changed =
        state->suspend_date_set
        && !same_date(state->suspend_day, state->suspend_month,
                      state->suspend_year, now);

    if (state->error_count > 0
        && (day_changed || midnight || suspend_date_changed)) {
        state->error_count = 0;
        state->suspended = 0;
        state->suspend_date_set = 0;
    }

    state->last_date_set = 1;
    state->last_day = now->day;
    state->last_month = now->month;
    state->last_year = now->year;
    state->suspended = (uint8_t)(state->error_count == limit);

    return (uint8_t)(day_changed || midnight);
}
