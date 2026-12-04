#ifndef ND_CORE_BUS_H
#define ND_CORE_BUS_H

#include <stdint.h>

#ifndef ND_BUS_MAX_SUBSCRIBERS
#define ND_BUS_MAX_SUBSCRIBERS 32
#endif

typedef enum {
    ND_EVENT_TICK_SECOND = 0,
    ND_EVENT_TICK_MINUTE,
    ND_EVENT_POWER_CHANGE,
    ND_EVENT_KEY,
    ND_EVENT_ALARM,
    ND_EVENT_TOPIC_COUNT
} nd_event_topic_t;

typedef struct {
    nd_event_topic_t topic;
    uint32_t timestamp_ms;
    union {
        struct {
            uint8_t key;
            uint8_t state;
        } key;
        struct {
            uint8_t on;
        } power;
        struct {
            uint32_t mask;
        } alarm;
    } data;
} nd_event_t;

typedef void (*nd_event_handler_t)(void *ctx, const nd_event_t *event);

/*
 * The bus is a fixed-size system service. Subscriptions are registered during
 * startup and are not removed at runtime. Publish is synchronous and must run
 * in task context; an ISR posts to a queue owned by the platform layer.
 * The caller owns the subscription storage; nothing is global.
 */
typedef struct nd_bus nd_bus_t;

#if UINTPTR_MAX > 0xFFFFFFFFu
#define ND_BUS_STORAGE_BYTES 776u
#else
#define ND_BUS_STORAGE_BYTES 388u
#endif
typedef union {
    uint8_t bytes[ND_BUS_STORAGE_BYTES];
    uintptr_t align;
} nd_bus_storage_t;

static inline nd_bus_t *nd_bus_of(nd_bus_storage_t *storage)
{
    return (nd_bus_t *)(void *)storage;
}

static inline const nd_bus_t *nd_bus_of_const(const nd_bus_storage_t *storage)
{
    return (const nd_bus_t *)(const void *)storage;
}

nd_bus_t *nd_bus_init(nd_bus_storage_t *storage);
void nd_bus_reset(nd_bus_t *bus);

int nd_bus_subscribe(nd_bus_t *bus, nd_event_topic_t topic,
                     nd_event_handler_t handler, void *ctx);

/*
 * Returns the number of subscribers that handled the event, or -1 when the
 * event is invalid.
 */
int nd_bus_publish(nd_bus_t *bus, const nd_event_t *event);

#endif
