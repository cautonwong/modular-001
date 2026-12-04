#ifndef ND_DOMAIN_EVENTS_POWER_OFF_H
#define ND_DOMAIN_EVENTS_POWER_OFF_H

#include <stdint.h>

#include "domains/telemetry/events/duration.h"

typedef struct {
    uint8_t debounce_seconds;
} nd_power_off_rule_t;

typedef struct nd_power_off_state nd_power_off_state_t;

#define ND_POWER_OFF_STATE_STORAGE_BYTES 12u
typedef union {
    uint8_t bytes[ND_POWER_OFF_STATE_STORAGE_BYTES];
    uint32_t align;
} nd_power_off_state_storage_t;

static inline nd_power_off_state_t *
nd_power_off_state_of(nd_power_off_state_storage_t *storage)
{
    return (nd_power_off_state_t *)(void *)storage;
}

static inline const nd_power_off_state_t *
nd_power_off_state_of_const(const nd_power_off_state_storage_t *storage)
{
    return (const nd_power_off_state_t *)(const void *)storage;
}

typedef struct {
    uint8_t duration;
    uint8_t active;
    uint32_t accumulated_seconds;
    uint32_t accumulated_low_power_seconds;
} nd_power_off_state_view_t;

void nd_power_off_state_get(const nd_power_off_state_t *state,
                            nd_power_off_state_view_t *view);
void nd_power_off_state_set(nd_power_off_state_t *state,
                            const nd_power_off_state_view_t *view);

/*
 * The event holds while every phase stays below the threshold. An empty phase
 * list never raises the event.
 */
nd_event_transition_t nd_power_off_step(nd_power_off_state_t *state,
                                        const nd_power_off_rule_t *rule,
                                        const uint32_t *phase_voltages,
                                        uint8_t phase_count, uint32_t threshold,
                                        uint8_t low_power);

#endif
