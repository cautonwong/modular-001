#include "targets/idis_ip_meter/cosem/nd_idis_event.h"

#include <stddef.h>
#include <string.h>

void nd_idis_event_init(nd_idis_event_state_t *state,
                        const nd_idis_event_rule_t *rules, uint16_t count)
{
    if (state == NULL) {
        return;
    }
    memset(state, 0, sizeof(*state));
    nd_alarm_init(&state->alarm, rules, count);
    state->latest_event_code = 255;
    for (size_t index = 0; index < sizeof(state->counters)
                                      / sizeof(state->counters[0]); index++) {
        state->counters[index] = 0;
    }
}

void nd_idis_event_bind_log(nd_idis_event_state_t *state,
                            nd_idis_profile_state_t *log_profile,
                            const nd_cosem_port_t *port,
                            const nd_clock_port_t *clock, uint8_t client_sap)
{
    if (state == NULL) {
        return;
    }
    state->log_profile = log_profile;
    state->port = port;
    state->clock = clock;
    state->client_sap = client_sap;
}

int nd_idis_event_raise(nd_idis_event_state_t *state, uint16_t event_code)
{
    if (state == NULL) {
        return -1;
    }
    state->latest_event_code = (uint8_t)event_code;
    state->counters[0]++;
    (void)nd_alarm_raise(&state->alarm, event_code);

    if (state->log_profile != NULL && state->port != NULL
        && state->clock != NULL && state->clock->read != NULL) {
        nd_dlms_datetime_t now;
        if (state->clock->read(state->clock->ctx, &now) == 0) {
            nd_clock_value_t clock = {
                .time = {
                    .second = now.second,
                    .minute = now.minute,
                    .hour = now.hour,
                    .day = now.day,
                    .month = now.month,
                    .year = now.year,
                },
                .deviation = now.deviation,
                .status = now.status,
            };
            (void)nd_idis_profile_capture(state->log_profile, state->port,
                                          state->client_sap, &clock);
        }
    }
    return 0;
}

int nd_idis_event_save(const nd_idis_event_state_t *state, nd_store_t *store,
                       uint32_t offset)
{
    if (state == NULL || store == NULL) {
        return -1;
    }
    nd_idis_event_record_t record = {
        .magic = ND_IDIS_EVENT_MAGIC,
        .latest_event_code = state->latest_event_code,
    };
    memcpy(record.counters, state->counters, sizeof(record.counters));
    memcpy(record.registers, state->alarm.registers,
           sizeof(record.registers));
    memcpy(record.filters, state->alarm.filters, sizeof(record.filters));
    return nd_store_write(store, offset, (const uint8_t *)&record,
                          sizeof(record));
}

int nd_idis_event_load(nd_idis_event_state_t *state, nd_store_t *store,
                       uint32_t offset)
{
    if (state == NULL || store == NULL) {
        return -1;
    }
    nd_idis_event_record_t record;
    if (nd_store_read(store, offset, (uint8_t *)&record, sizeof(record)) != 0
        || record.magic != ND_IDIS_EVENT_MAGIC) {
        return -1;
    }
    state->latest_event_code = record.latest_event_code;
    memcpy(state->counters, record.counters, sizeof(state->counters));
    memcpy(state->alarm.registers, record.registers,
           sizeof(state->alarm.registers));
    memcpy(state->alarm.filters, record.filters, sizeof(state->alarm.filters));
    return 0;
}
