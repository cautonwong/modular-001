#include "protection.h"

#include <string.h>

#include "targets/energy_control/rn8615_dualcore/board/board.h"

void protection_init(protection_t *protection, uint32_t threshold_ma)
{
    memset(protection, 0, sizeof(*protection));
    protection->over = nd_over_current_state_of(&protection->over_storage);
    protection->average = nd_measurement_average_init(
        &protection->average_storage);
    protection->threshold_ma = threshold_ma;
}

void protection_set_threshold(protection_t *protection, uint32_t threshold_ma)
{
    if (protection != NULL && threshold_ma != 0u) {
        protection->threshold_ma = threshold_ma;
    }
}

int32_t protection_average(const protection_t *protection)
{
    return protection == NULL ? 0 : protection->average_ma;
}

int protection_step(protection_t *protection, uint32_t tick,
                    int32_t current_ma)
{
    nd_over_current_rule_t rule;
    nd_event_transition_t transition;
    nd_measurement_value_t sample;
    nd_measurement_value_t average;
    int events = 0;

    sample.value = current_ma;
    sample.scaler = 0;
    sample.unit = ND_MEASUREMENT_UNIT_AMPERE;
    sample.phase = ND_MEASURE_PHASE_TOTAL;
    sample.status = 0u;
    if (protection->average != NULL
        && nd_measurement_average_add(protection->average, &sample) == 0
        && nd_measurement_average_value(protection->average, &average) == 0) {
        protection->average_ma = (int32_t)average.value;
    }

    rule.threshold = protection->threshold_ma;
    rule.debounce_seconds = 0u;
    transition = nd_over_current_step(protection->over, &rule, current_ma);
    if (transition == ND_EVENT_STARTED) {
        protection->tripped = 1u;
        events |= PROTECTION_TRIPPED;
    } else if (transition == ND_EVENT_ENDED) {
        protection->tripped = 0u;
        events |= PROTECTION_RECOVERED;
    }
    protection->seconds = tick / BOARD_SYSTIMER_HZ;
    return events;
}
