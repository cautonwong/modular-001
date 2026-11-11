#include "targets/idis_ip_meter/cosem/nd_idis_event.h"

#include <stddef.h>

void nd_idis_event_init(nd_idis_event_state_t *state,
                        const nd_idis_event_rule_t *rules, uint16_t count)
{
    if (state == NULL) {
        return;
    }
    nd_alarm_init(&state->alarm, rules, count);
    state->latest_event_code = 255;
    for (size_t index = 0; index < sizeof(state->counters)
                                      / sizeof(state->counters[0]); index++) {
        state->counters[index] = 0;
    }
}

int nd_idis_event_raise(nd_idis_event_state_t *state, uint16_t event_code)
{
    if (state == NULL) {
        return -1;
    }
    state->latest_event_code = (uint8_t)event_code;
    state->counters[0]++;
    (void)nd_alarm_raise(&state->alarm, event_code);
    return 0;
}
