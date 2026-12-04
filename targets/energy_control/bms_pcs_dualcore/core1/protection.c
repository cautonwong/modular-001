#include "targets/energy_control/bms_pcs_dualcore/core1/protection.h"

#include <string.h>

#include "targets/energy_control/bms_pcs_dualcore/board/board.h"

void protection_init(protection_t *protection, uint32_t threshold_ma)
{
    memset(protection, 0, sizeof(*protection));
    protection->load = load_control_init(&protection->load_storage);
    protection->over = nd_over_current_state_of(&protection->over_storage);
    protection->demand_config.max_slide = 1u;
    protection->demand_config.sliding = 0u;
    protection->demand_config.slide_num = 0u;
    protection->demand_config.mode = 0u;
    protection->demand_config.slide = protection->demand_slide;
    protection->demand = nd_demand_init(&protection->demand_storage,
                                        &protection->demand_config);
    protection->threshold_ma = threshold_ma;
}

void protection_set_threshold(protection_t *protection, uint32_t threshold_ma)
{
    if (protection != NULL && threshold_ma != 0u) {
        protection->threshold_ma = threshold_ma;
    }
}

uint32_t protection_demand(const protection_t *protection)
{
    if (protection == NULL || protection->demand == NULL) {
        return 0u;
    }
    return nd_demand_value(protection->demand);
}

int protection_step(protection_t *protection, uint32_t tick,
                    int32_t current_ma)
{
    nd_over_current_rule_t rule;
    nd_event_transition_t transition;
    int events = 0;
    uint32_t second;

    rule.threshold = protection->threshold_ma;
    rule.debounce_seconds = 0u;
    transition = nd_over_current_step(protection->over, &rule, current_ma);
    if (transition == ND_EVENT_STARTED) {
        load_control_set_command(protection->load, ND_LOAD_REMOTE_OFF);
        protection->tripped = 1u;
        events |= PROTECTION_TRIPPED;
    } else if (transition == ND_EVENT_ENDED) {
        load_control_set_command(protection->load, ND_LOAD_REMOTE_ON);
        protection->tripped = 0u;
        events |= PROTECTION_RECOVERED;
    }

    second = tick / BOARD_TICK_HZ;
    if (second != protection->seconds) {
        nd_load_inputs_t inputs;
        nd_load_actions_t actions;

        protection->seconds = second;
        memset(&inputs, 0, sizeof(inputs));
        memset(&actions, 0, sizeof(actions));
        inputs.current = current_ma;
        inputs.voltage = 230000u;
        inputs.volt_low = 180000u;
        inputs.volt_high = 260000u;
        inputs.protection_current = protection->threshold_ma;
        inputs.protection_minutes = 1u;
        load_control_second(protection->load, &inputs, &actions);
        if (actions.disconnect != 0u) {
            protection->tripped = 1u;
            events |= PROTECTION_TRIPPED;
        }
        nd_demand_on_second(protection->demand,
                            (int32_t)((uint32_t)current_ma * 230u / 1000u));
    }
    return events;
}
