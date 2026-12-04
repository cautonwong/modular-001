#include "components/core/bus/nd_bus.h"

#include <stddef.h>

typedef struct {
    nd_event_topic_t topic;
    nd_event_handler_t handler;
    void *ctx;
} nd_bus_subscription_t;

struct nd_bus {
    nd_bus_subscription_t subscriptions[ND_BUS_MAX_SUBSCRIBERS];
    size_t subscription_count;
};

_Static_assert(sizeof(struct nd_bus) <= ND_BUS_STORAGE_BYTES,
               "nd_bus_storage_t is too small");
_Static_assert(_Alignof(struct nd_bus) <= _Alignof(nd_bus_storage_t),
               "nd_bus_storage_t is under-aligned");

nd_bus_t *nd_bus_init(nd_bus_storage_t *storage)
{
    if (storage == NULL) {
        return NULL;
    }
    nd_bus_t *bus = nd_bus_of(storage);
    nd_bus_reset(bus);
    return bus;
}

void nd_bus_reset(nd_bus_t *bus)
{
    if (bus == NULL) {
        return;
    }
    for (size_t i = 0; i < ND_BUS_MAX_SUBSCRIBERS; i++) {
        bus->subscriptions[i].topic = ND_EVENT_TOPIC_COUNT;
        bus->subscriptions[i].handler = NULL;
        bus->subscriptions[i].ctx = NULL;
    }
    bus->subscription_count = 0;
}

int nd_bus_subscribe(nd_bus_t *bus, nd_event_topic_t topic,
                     nd_event_handler_t handler, void *ctx)
{
    if (bus == NULL || handler == NULL || topic >= ND_EVENT_TOPIC_COUNT
        || bus->subscription_count >= ND_BUS_MAX_SUBSCRIBERS) {
        return -1;
    }

    bus->subscriptions[bus->subscription_count].topic = topic;
    bus->subscriptions[bus->subscription_count].handler = handler;
    bus->subscriptions[bus->subscription_count].ctx = ctx;
    bus->subscription_count++;
    return 0;
}

int nd_bus_publish(nd_bus_t *bus, const nd_event_t *event)
{
    size_t snapshot;
    int handled = 0;

    if (bus == NULL || event == NULL || event->topic >= ND_EVENT_TOPIC_COUNT) {
        return -1;
    }

    snapshot = bus->subscription_count;
    for (size_t i = 0; i < snapshot; i++) {
        if ((bus->subscriptions[i].topic != event->topic)
            || (bus->subscriptions[i].handler == NULL)) {
            continue;
        }
        bus->subscriptions[i].handler(bus->subscriptions[i].ctx, event);
        handled++;
    }
    return handled;
}
