#ifndef ND_IDIS_EVENT_H
#define ND_IDIS_EVENT_H

#include <stdint.h>

#include "targets/idis_ip_meter/cosem/nd_alarm_state.h"

typedef struct {
    nd_alarm_state_t alarm;
    uint8_t latest_event_code;
    uint32_t counters[8];
} nd_idis_event_state_t;

void nd_idis_event_init(nd_idis_event_state_t *state,
                        const nd_idis_event_rule_t *rules, uint16_t count);

int nd_idis_event_raise(nd_idis_event_state_t *state, uint16_t event_code);

#endif
