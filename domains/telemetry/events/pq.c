#include "domains/telemetry/events/pq.h"
#include "domains/common/calendar.h"

#include <string.h>

struct nd_pq_state {
    nd_pq_config_t config;
    uint16_t sag_count;
    uint16_t swell_count;
    uint16_t frequency_low_count;
    uint16_t frequency_high_count;
    uint16_t unbalance_count;
    uint16_t cut_count;
    uint8_t sag_active;
    uint8_t swell_active;
    uint8_t frequency_low_active;
    uint8_t frequency_high_active;
    uint8_t unbalance_active;
    uint8_t cut_active;
    /* Per-phase statistics exposed as IC3 registers (1-0:32/52/72.x). */
    uint16_t sag_phase_count[3];
    uint32_t sag_phase_duration[3];
    int32_t sag_phase_magnitude[3];
    uint16_t sag_phase_timer[3];
    uint8_t sag_phase_active[3];
    uint16_t swell_phase_count[3];
    uint32_t swell_phase_duration[3];
    int32_t swell_phase_magnitude[3];
    uint16_t swell_phase_timer[3];
    uint8_t swell_phase_active[3];
};

_Static_assert(sizeof(struct nd_pq_state) <= ND_PQ_STATE_STORAGE_BYTES,
               "nd_pq_state_storage_t is too small");
_Static_assert(_Alignof(struct nd_pq_state) <= _Alignof(nd_pq_state_storage_t),
               "nd_pq_state_storage_t is under-aligned");
_Static_assert(sizeof(struct nd_pq_state) == sizeof(nd_pq_state_view_t),
               "PQ view layout differs from the state");

void nd_pq_state_get(const nd_pq_state_t *state, nd_pq_state_view_t *view)
{
    memcpy(view, state, sizeof(*view));
}

void nd_pq_state_set(nd_pq_state_t *state, const nd_pq_state_view_t *view)
{
    memcpy(state, view, sizeof(*view));
}

nd_pq_config_t nd_pq_config_get(const nd_pq_state_t *state)
{
    nd_pq_config_t empty = {0};
    return state == NULL ? empty : state->config;
}

void nd_pq_config_set(nd_pq_state_t *state, const nd_pq_config_t *config)
{
    if (state != NULL && config != NULL) {
        state->config = *config;
    }
}

void nd_pq_init(nd_pq_state_t *state, const nd_pq_config_t *config)
{
    if (state == NULL) {
        return;
    }
    memset(state, 0, sizeof(*state));
    if (config != NULL) {
        state->config = *config;
    }
    if (state->config.phase_count == 0) {
        state->config.phase_count = 3;
    }
}

/* Single out-of-line copy: six inlined 64-bit clamps cost ~40 B each on the
 * Cortex-M0 -Os IDIS images. */
static __attribute__((noinline)) int32_t voltage_mv(int64_t value)
{
    if (value > INT32_MAX) {
        return INT32_MAX;
    }
    if (value < INT32_MIN) {
        return INT32_MIN;
    }
    return (int32_t)value;
}

static uint8_t emit(nd_event_record_t *events, uint8_t max_events,
                    uint8_t count, nd_event_kind_t kind,
                    const nd_datetime_t *now, uint8_t source, int32_t value,
                    uint32_t duration)
{
    if (count >= max_events) {
        return count;
    }
    events[count] = (nd_event_record_t){
        .kind = kind,
        .time = *now,
        .source = source,
        .severity = 2,
        .duration_seconds = duration,
        .value = value,
    };
    return (uint8_t)(count + 1);
}

static uint8_t debounce(uint16_t *counter, uint8_t *active, uint16_t limit,
                        uint8_t condition)
{
    if (!condition) {
        *counter = 0;
        *active = 0;
        return 0;
    }
    if (*counter < limit) {
        (*counter)++;
    }
    if (*counter >= limit && !*active) {
        *active = 1;
        return 1;
    }
    return 0;
}

static uint16_t effective_time(uint16_t specific, uint16_t fallback)
{
    uint16_t value = specific != 0 ? specific : fallback;
    return value == 0 ? 1 : value;
}

static void phase_stat(uint16_t *timer, uint8_t *active, uint16_t *count,
                       uint32_t *duration, int32_t *magnitude, uint16_t limit,
                       uint8_t condition, int32_t value, int sag)
{
    if (condition) {
        if (*timer < 0xFFFF) {
            (*timer)++;
        }
        if (*timer >= limit && !*active) {
            *active = 1;
            (*count)++;
            *magnitude = value;
        }
        if (*active) {
            if (sag ? value < *magnitude : value > *magnitude) {
                *magnitude = value;
            }
            *duration = *timer;
        }
    } else {
        if (*active) {
            *duration = *timer;
        }
        *active = 0;
        *timer = 0;
    }
}

uint8_t nd_pq_on_second(nd_pq_state_t *state,
                        const nd_measurement_value_t voltage[3],
                        const nd_measurement_value_t *frequency,
                        const nd_datetime_t *now,
                        nd_event_record_t *events, uint8_t max_events)
{
    if (state == NULL || voltage == NULL || now == NULL || events == NULL) {
        return 0;
    }
    uint16_t fallback = state->config.debounce_seconds;
    uint16_t sag_time =
        effective_time(state->config.sag_debounce_seconds, fallback);
    uint16_t swell_time =
        effective_time(state->config.swell_debounce_seconds, fallback);
    uint16_t cut_time =
        effective_time(state->config.cut_debounce_seconds, fallback);
    uint16_t other_time = effective_time(0, fallback);
    uint8_t count = 0;
    int32_t first_voltage = voltage_mv(voltage[0].value);
    int32_t min_voltage = first_voltage;
    int32_t max_voltage = first_voltage;
    uint8_t min_phase = 1;
    uint8_t max_phase = 1;
    int64_t sum = 0;
    /* The caller always passes the three-phase array; a configured count
     * above three must not read past it. */
    uint8_t phases = state->config.phase_count;
    if (phases == 0u || phases > 3u) {
        phases = 3u;
    }
    for (uint8_t phase = 0; phase < phases; phase++) {
        int32_t value = voltage_mv(voltage[phase].value);
        if (value < min_voltage) {
            min_voltage = value;
            min_phase = (uint8_t)(phase + 1);
        }
        if (value > max_voltage) {
            max_voltage = value;
            max_phase = (uint8_t)(phase + 1);
        }
        sum += voltage[phase].value;
        if (phase < 3) {
            phase_stat(&state->sag_phase_timer[phase],
                       &state->sag_phase_active[phase],
                       &state->sag_phase_count[phase],
                       &state->sag_phase_duration[phase],
                       &state->sag_phase_magnitude[phase], sag_time,
                       state->config.voltage_sag > 0
                           && voltage[phase].value < state->config.voltage_sag,
                       value, 1);
            phase_stat(&state->swell_phase_timer[phase],
                       &state->swell_phase_active[phase],
                       &state->swell_phase_count[phase],
                       &state->swell_phase_duration[phase],
                       &state->swell_phase_magnitude[phase], swell_time,
                       state->config.voltage_swell > 0
                           && voltage[phase].value > state->config.voltage_swell,
                       value, 0);
        }
    }
    uint8_t sag = state->config.voltage_sag > 0
        && min_voltage < state->config.voltage_sag;
    if (debounce(&state->sag_count, &state->sag_active, sag_time, sag)) {
        count = emit(events, max_events, count, ND_EVENT_VOLTAGE_SAG, now,
                     min_phase, min_voltage, sag_time);
    }
    uint8_t swell = state->config.voltage_swell > 0
        && max_voltage > state->config.voltage_swell;
    if (debounce(&state->swell_count, &state->swell_active, swell_time,
                 swell)) {
        count = emit(events, max_events, count, ND_EVENT_VOLTAGE_SWELL, now,
                     max_phase, max_voltage, swell_time);
    }
    uint8_t cut = state->config.voltage_cut > 0
        && min_voltage < state->config.voltage_cut;
    if (debounce(&state->cut_count, &state->cut_active, cut_time, cut)) {
        count = emit(events, max_events, count, ND_EVENT_VOLTAGE_MISSING, now,
                     min_phase, min_voltage, cut_time);
    }
    if (frequency != NULL) {
        uint8_t low = state->config.frequency_min > 0
            && frequency->value < state->config.frequency_min;
        if (debounce(&state->frequency_low_count,
                     &state->frequency_low_active, other_time, low)) {
            count = emit(events, max_events, count, ND_EVENT_FREQUENCY_LOW, now,
                         0, (int32_t)frequency->value, other_time);
        }
        uint8_t high = state->config.frequency_max > 0
            && frequency->value > state->config.frequency_max;
        if (debounce(&state->frequency_high_count,
                     &state->frequency_high_active, other_time, high)) {
            count = emit(events, max_events, count, ND_EVENT_FREQUENCY_HIGH,
                         now, 0, (int32_t)frequency->value, other_time);
        }
    }
    if (phases == 3 && state->config.unbalance_permille > 0) {
        /* 64-bit: deviation * 1000 overflows int32 for realistic kV values. */
        int64_t average = ND_DIV_S64_U32(sum, phases);
        int64_t deviation = 0;
        for (uint8_t phase = 0; phase < phases; phase++) {
            int64_t diff = voltage[phase].value - average;
            if (diff < 0) {
                diff = -diff;
            }
            if (diff > deviation) {
                deviation = diff;
            }
        }
        if (average < 0) {
            average = -average;
        }
        uint8_t unbalance = average > 0
            && (uint64_t)deviation * 1000u
                   > (uint64_t)state->config.unbalance_permille
                         * (uint64_t)average;
        if (debounce(&state->unbalance_count, &state->unbalance_active,
                     other_time, unbalance)) {
            int64_t permille = 0;
            if (average > 0) {
                uint64_t numerator = (uint64_t)deviation * 1000u;
                uint64_t denominator = (uint64_t)average;
                while (denominator > UINT32_MAX) {
                    denominator >>= 1;
                    numerator >>= 1;
                }
                permille = (int64_t)ND_DIV_U64_U32(
                    numerator, (uint32_t)denominator);
            }
            count = emit(events, max_events, count,
                         ND_EVENT_VOLTAGE_UNBALANCE, now, 0,
                         permille > INT32_MAX ? INT32_MAX : (int32_t)permille,
                         other_time);
        }
    }
    return count;
}
