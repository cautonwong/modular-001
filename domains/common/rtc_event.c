#include "domains/common/rtc_event.h"

#include <stddef.h>

struct nd_rtc_events {
    nd_spsc_ring_t *p0;
    nd_spsc_ring_t *p1;
    nd_spsc_ring_t *p2;
    uint8_t ring_area[ND_RTC_RING_AREA_BYTES];
};

_Static_assert(sizeof(struct nd_rtc_events) <= sizeof(nd_rtc_events_storage_t),
               "rtc events storage too small");

static nd_spsc_ring_t *tier_ring(nd_rtc_events_t *events,
                                 nd_rtc_event_type_t type)
{
    switch (type) {
    case EVT_BROWNOUT:
    case EVT_PULSE:
    case EVT_CSS:
    case EVT_CLOCK_FAULT:
        return events->p0;
    case EVT_LPTIM_TICK:
    case EVT_IO_DONE:
    case EVT_NPU_DONE:
    case EVT_IPC:
        return events->p1;
    case EVT_RX_FRAME:
    case EVT_UI:
        return events->p2;
    default:
        return NULL;
    }
}

nd_rtc_events_t *nd_rtc_events_init(nd_rtc_events_storage_t *storage,
                                    uint32_t p0_capacity, uint32_t p1_capacity,
                                    uint32_t p2_capacity)
{
    struct nd_rtc_events *events = (struct nd_rtc_events *)storage;
    uint8_t *area;

    if (storage == NULL || p0_capacity == 0u
        || p0_capacity > ND_RTC_P0_CAPACITY || p1_capacity == 0u
        || p1_capacity > ND_RTC_P1_CAPACITY || p2_capacity == 0u
        || p2_capacity > ND_RTC_P2_CAPACITY) {
        return NULL;
    }
    area = events->ring_area;
    events->p0 = nd_spsc_init_blob(area, ND_SPSC_BYTES(p0_capacity),
                                   p0_capacity);
    area += ND_SPSC_BYTES(p0_capacity);
    events->p1 = nd_spsc_init_blob(area, ND_SPSC_BYTES(p1_capacity),
                                   p1_capacity);
    area += ND_SPSC_BYTES(p1_capacity);
    events->p2 = nd_spsc_init_blob(area, ND_SPSC_BYTES(p2_capacity),
                                   p2_capacity);
    if (events->p0 == NULL || events->p1 == NULL || events->p2 == NULL) {
        return NULL;
    }
    return events;
}

int nd_rtc_post(nd_rtc_events_t *events, nd_rtc_event_type_t type,
                uint32_t data)
{
    nd_spsc_item_t item;
    nd_spsc_ring_t *ring;

    if (events == NULL) {
        return -1;
    }
    ring = tier_ring(events, type);
    if (ring == NULL) {
        return -2;
    }
    item.type = (uint32_t)type;
    item.data = data;
    return nd_spsc_push(ring, &item);
}

int nd_rtc_fetch(nd_rtc_events_t *events, nd_rtc_event_t *event)
{
    nd_spsc_item_t item;

    if (events == NULL || event == NULL) {
        return 0;
    }
    if (nd_spsc_pop(events->p0, &item) != 0
        || nd_spsc_pop(events->p1, &item) != 0
        || nd_spsc_pop(events->p2, &item) != 0) {
        event->type = item.type;
        event->data = item.data;
        return 1;
    }
    return 0;
}

int nd_rtc_events_empty(const nd_rtc_events_t *events)
{
    if (events == NULL) {
        return 1;
    }
    return nd_spsc_empty(events->p0) && nd_spsc_empty(events->p1)
           && nd_spsc_empty(events->p2);
}

uint32_t nd_rtc_events_pending(const nd_rtc_events_t *events)
{
    if (events == NULL) {
        return 0u;
    }
    return nd_spsc_count(events->p0) + nd_spsc_count(events->p1)
           + nd_spsc_count(events->p2);
}

int nd_rtc_poll_once(nd_rtc_events_t *events,
                     nd_rtc_event_handler_t handler, void *ctx)
{
    nd_rtc_event_t event;

    if (nd_rtc_fetch(events, &event) == 0) {
        return 0;
    }
    if (handler != NULL && handler(&event, ctx) != 0) {
        return -1;
    }
    return 1;
}
