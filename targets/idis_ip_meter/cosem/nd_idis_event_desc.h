#ifndef ND_IDIS_EVENT_DESC_H
#define ND_IDIS_EVENT_DESC_H

#include "domain/events/event_record.h"

typedef struct {
    uint16_t code;
    nd_event_kind_t kind;
    uint8_t source;
    uint8_t severity;
} nd_idis_event_descriptor_t;

const nd_idis_event_descriptor_t *nd_idis_event_describe(uint16_t code);

#endif
