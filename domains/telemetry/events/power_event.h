#ifndef ND_DOMAIN_EVENTS_POWER_EVENT_H
#define ND_DOMAIN_EVENTS_POWER_EVENT_H

#include <stdint.h>

typedef struct nd_event_power_resume_state nd_event_power_resume_state_t;

#define ND_EVENT_POWER_RESUME_STATE_STORAGE_BYTES 24u
typedef union {
    uint8_t bytes[ND_EVENT_POWER_RESUME_STATE_STORAGE_BYTES];
    uint32_t align;
} nd_event_power_resume_state_storage_t;

static inline nd_event_power_resume_state_t *
nd_event_power_resume_state_of(nd_event_power_resume_state_storage_t *storage)
{
    return (nd_event_power_resume_state_t *)(void *)storage;
}

static inline const nd_event_power_resume_state_t *
nd_event_power_resume_state_of_const(
    const nd_event_power_resume_state_storage_t *storage)
{
    return (const nd_event_power_resume_state_t *)(const void *)storage;
}

typedef struct {
    uint32_t power_off_acc;
    uint32_t power_off_low;
    uint32_t cover_open_acc;
    uint32_t cover_open_low;
    uint32_t power_abnormal_acc;
    uint32_t power_abnormal_low;
} nd_event_power_resume_view_t;

void nd_event_power_resume_get(const nd_event_power_resume_state_t *state,
                               nd_event_power_resume_view_t *view);
void nd_event_power_resume_set(nd_event_power_resume_state_t *state,
                               const nd_event_power_resume_view_t *view);

/* Folds the low-power accumulators into the event duration and clears them. */
void nd_event_power_resume(nd_event_power_resume_state_t *state);

#endif
