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
    nd_event_log_init(&state->log);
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

static uint8_t status_bits_for_code(uint16_t event_code)
{
    switch (event_code) {
    case 1:
        return ND_PROFILE_STATUS_PDN;
    case 4:
    case 5:
        return ND_PROFILE_STATUS_CAD;
    case 6:
        return ND_PROFILE_STATUS_CIV | ND_PROFILE_STATUS_DNV;
    case 12:
    case 13:
    case 14:
    case 15:
    case 16:
        return ND_PROFILE_STATUS_ERR | ND_PROFILE_STATUS_DNV;
    default:
        return 0;
    }
}

static nd_event_kind_t kind_for_code(uint16_t event_code)
{
    switch (event_code) {
    case 1:
        return ND_EVENT_POWER_OFF;
    case 39:
    case 43:
        return ND_EVENT_COVER_OPEN;
    case 88:
        return ND_EVENT_NEUTRAL_CURRENT;
    default:
        return ND_EVENT_GENERIC;
    }
}

void nd_idis_event_bind_profiles(nd_idis_event_state_t *state,
                                 nd_idis_profiles_t *profiles)
{
    if (state != NULL) {
        state->profiles = profiles;
        for (uint8_t index = 0; profiles != NULL && index < profiles->count;
             index++) {
            nd_idis_profile_set_status(&profiles->items[index],
                                       state->profile_status);
        }
    }
}

int nd_idis_event_raise(nd_idis_event_state_t *state, uint16_t event_code)
{
    return nd_idis_event_raise_ex(state, event_code, 0, 0, 0, event_code);
}

int nd_idis_event_raise_ex(nd_idis_event_state_t *state, uint16_t event_code,
                           uint8_t source, uint8_t severity,
                           uint32_t duration_seconds, int32_t value)
{
    if (state == NULL) {
        return -1;
    }
    nd_dlms_datetime_t now = {0};
    int have_now = state->clock != NULL && state->clock->read != NULL
        && state->clock->read(state->clock->ctx, &now) == 0;
    nd_event_record_t record = {
        .kind = kind_for_code(event_code),
        .source = source,
        .severity = severity,
        .duration_seconds = duration_seconds,
        .time = {
            .second = now.second,
            .minute = now.minute,
            .hour = now.hour,
            .day = now.day,
            .month = now.month,
            .year = now.year,
        },
        .value = value,
    };
    (void)nd_event_log_append(&state->log, &record);
    uint8_t bits = status_bits_for_code(event_code);
    if (bits != 0) {
        nd_profile_status_set(&state->profile_status, bits);
        if (state->log_profile != NULL) {
            nd_idis_profile_set_status(state->log_profile, state->profile_status);
        }
        if (state->profiles != NULL) {
            for (uint8_t index = 0; index < state->profiles->count; index++) {
                nd_idis_profile_set_status(&state->profiles->items[index],
                                           state->profile_status);
            }
        }
    }
    state->latest_event_code = (uint8_t)event_code;
    state->counters[0]++;
    (void)nd_alarm_raise(&state->alarm, event_code);

    if (have_now && state->log_profile != NULL && state->port != NULL) {
        nd_clock_value_t clock = {
            .time = {
                .second = now.second,
                .minute = now.minute,
                .hour = now.hour,
                .day = now.day,
                .month = now.month,
                .year = now.year,
            },
            .day_of_week = now.day_of_week,
            .deviation = now.deviation,
            .status = now.status,
        };
        (void)nd_idis_profile_capture(state->log_profile, state->port,
                                      state->client_sap, &clock);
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
        .profile_status = state->profile_status,
        .log_count = (uint8_t)state->log.count,
        .log_head = (uint8_t)state->log.head,
    };
    memcpy(record.log, state->log.entries, sizeof(record.log));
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
    state->profile_status = record.profile_status;
    state->log.count = record.log_count <= ND_EVENT_LOG_MAX ? record.log_count
                                                             : ND_EVENT_LOG_MAX;
    state->log.head = record.log_head < ND_EVENT_LOG_MAX ? record.log_head : 0;
    memcpy(state->log.entries, record.log, sizeof(record.log));
    memcpy(state->counters, record.counters, sizeof(state->counters));
    memcpy(state->alarm.registers, record.registers,
           sizeof(state->alarm.registers));
    memcpy(state->alarm.filters, record.filters, sizeof(state->alarm.filters));
    return 0;
}
