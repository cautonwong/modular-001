#ifndef ND_DOMAIN_COMMON_RTC_EVENT_H
#define ND_DOMAIN_COMMON_RTC_EVENT_H

#include <stdint.h>

#include "domains/common/spsc_ring.h"

/* Zero-OS RTC event dispatcher. Three strict priority tiers; a fetch always
 * drains P0 before P1 before P2. Producers are ISR or main-side posters;
 * only the RTC poll loop consumes. */

typedef enum {
    EVT_BROWNOUT = 0,
    EVT_PULSE,
    EVT_CSS,
    EVT_CLOCK_FAULT,
    EVT_LPTIM_TICK,
    EVT_IO_DONE,
    EVT_NPU_DONE,
    EVT_IPC,
    EVT_RX_FRAME,
    EVT_UI,
    EVT_TYPE_COUNT
} nd_rtc_event_type_t;

typedef struct {
    uint32_t type;
    uint32_t data;
} nd_rtc_event_t;

_Static_assert(sizeof(nd_rtc_event_t) == sizeof(nd_spsc_item_t),
               "event and ring item must match");

#define ND_RTC_P0_CAPACITY 8u
#define ND_RTC_P1_CAPACITY 16u
#define ND_RTC_P2_CAPACITY 8u
#define ND_RTC_RING_AREA_BYTES                                    \
    (ND_SPSC_BYTES(ND_RTC_P0_CAPACITY)                            \
     + ND_SPSC_BYTES(ND_RTC_P1_CAPACITY)                          \
     + ND_SPSC_BYTES(ND_RTC_P2_CAPACITY))
#define ND_RTC_EVENTS_STORAGE_SIZE 368u

typedef union {
    uint64_t align;
    uint8_t bytes[ND_RTC_EVENTS_STORAGE_SIZE];
} nd_rtc_events_storage_t;

typedef struct nd_rtc_events nd_rtc_events_t;

typedef int (*nd_rtc_event_handler_t)(const nd_rtc_event_t *event, void *ctx);

nd_rtc_events_t *nd_rtc_events_init(nd_rtc_events_storage_t *storage,
                                    uint32_t p0_capacity, uint32_t p1_capacity,
                                    uint32_t p2_capacity);

/* 0 when queued, -1 when the tier is full, -2 for an unknown type. */
int nd_rtc_post(nd_rtc_events_t *events, nd_rtc_event_type_t type,
                uint32_t data);

/* 1 when an event was fetched, 0 when all tiers are empty. */
int nd_rtc_fetch(nd_rtc_events_t *events, nd_rtc_event_t *event);

int nd_rtc_events_empty(const nd_rtc_events_t *events);
uint32_t nd_rtc_events_pending(const nd_rtc_events_t *events);

/* One RTC step: fetch the highest-priority event and invoke the handler.
 * Returns 0 when empty, 1 when one event was handled, -1 when the handler
 * failed. No loop, no sleep, no OS header. */
int nd_rtc_poll_once(nd_rtc_events_t *events,
                     nd_rtc_event_handler_t handler, void *ctx);

#endif
