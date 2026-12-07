#ifndef ND_DOMAIN_EVENTS_MAC_SUSPEND_H
#define ND_DOMAIN_EVENTS_MAC_SUSPEND_H

#include <stdint.h>

#include "domains/common/calendar.h"

typedef struct nd_mac_suspend_state nd_mac_suspend_state_t;

#define ND_MAC_SUSPEND_STATE_STORAGE_BYTES 14u
typedef union {
    uint8_t bytes[ND_MAC_SUSPEND_STATE_STORAGE_BYTES];
    uint16_t align;
} nd_mac_suspend_state_storage_t;

static inline nd_mac_suspend_state_t *
nd_mac_suspend_state_of(nd_mac_suspend_state_storage_t *storage)
{
    return (nd_mac_suspend_state_t *)(void *)storage;
}

static inline const nd_mac_suspend_state_t *
nd_mac_suspend_state_of_const(const nd_mac_suspend_state_storage_t *storage)
{
    return (const nd_mac_suspend_state_t *)(const void *)storage;
}

typedef struct {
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
} nd_mac_suspend_state_view_t;

void nd_mac_suspend_state_get(const nd_mac_suspend_state_t *state,
                              nd_mac_suspend_state_view_t *view);
void nd_mac_suspend_state_set(nd_mac_suspend_state_t *state,
                              const nd_mac_suspend_state_view_t *view);

/* Counts one MAC error and suspends when the daily limit is reached. */
void nd_mac_suspend_add(nd_mac_suspend_state_t *state, uint16_t limit,
                        const nd_datetime_t *now);

/* Applies the daily rollover. Returns 1 when the caller should clear its
 * password-error counter, which shares the same day boundary. */
uint8_t nd_mac_suspend_step(nd_mac_suspend_state_t *state, uint16_t limit,
                            const nd_datetime_t *now);

#endif
