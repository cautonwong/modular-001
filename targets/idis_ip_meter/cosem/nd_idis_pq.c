#include "targets/idis_ip_meter/cosem/nd_idis_pq.h"

#include <string.h>

void nd_idis_pq_init(nd_pq_state_t *state, const nd_pq_config_t *config)
{
    nd_pq_init(state, config);
}

static uint16_t event_code(nd_event_kind_t kind)
{
    switch (kind) {
    case ND_EVENT_VOLTAGE_SAG:
        return 76;
    case ND_EVENT_VOLTAGE_SWELL:
        return 79;
    case ND_EVENT_FREQUENCY_LOW:
        return 92;
    case ND_EVENT_FREQUENCY_HIGH:
        return 93;
    case ND_EVENT_VOLTAGE_UNBALANCE:
        return 90;
    default:
        return 0;
    }
}

int nd_idis_pq_on_second(nd_pq_state_t *state,
                         const nd_measurement_port_t *measurement,
                         nd_idis_event_state_t *events,
                         const nd_datetime_t *now)
{
    if (state == NULL || measurement == NULL || measurement->read == NULL
        || events == NULL || now == NULL) {
        return -1;
    }
    nd_measurement_value_t voltage[3];
    for (uint8_t phase = 0; phase < 3; phase++) {
        if (measurement->read(measurement->ctx, ND_MEASURE_VOLTAGE,
                              (uint8_t)(phase + 1), &voltage[phase]) != 0) {
            return -1;
        }
    }
    nd_measurement_value_t frequency;
    if (measurement->read(measurement->ctx, ND_MEASURE_FREQUENCY,
                          ND_MEASURE_PHASE_TOTAL, &frequency) != 0) {
        return -1;
    }
    nd_event_record_t records[4];
    uint8_t count = nd_pq_on_second(state, voltage, &frequency, now, records,
                                    4);
    for (uint8_t index = 0; index < count; index++) {
        uint16_t code = event_code(records[index].kind);
        if (code != 0) {
            (void)nd_idis_event_raise_kind(
                events, records[index].kind, code, records[index].source,
                records[index].severity, records[index].duration_seconds,
                records[index].value);
        }
    }
    return count;
}
