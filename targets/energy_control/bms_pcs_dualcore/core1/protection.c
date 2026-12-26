#include "targets/energy_control/bms_pcs_dualcore/core1/protection.h"

#include <string.h>

#include "targets/energy_control/bms_pcs_dualcore/board/board.h"

typedef struct {
    uint8_t command;
    uint8_t priority;
    uint8_t lease_required;
    uint8_t allow_lockout;
    uint32_t duration_ticks;
} nd_act_rule_t;

static const nd_act_rule_t k_act_whitelist[] = {
    { ND_ACT_CMD_DERATE, ND_ACT_PRIO_LOW, 1u, 0u, 4u },
    { ND_ACT_CMD_LOAD_ON, ND_ACT_PRIO_NORMAL, 1u, 0u, 2u },
    { ND_ACT_CMD_LOAD_OFF, ND_ACT_PRIO_HIGH, 0u, 1u, 1u },
    { ND_ACT_CMD_TRIP_RESET, ND_ACT_PRIO_CRITICAL, 1u, 1u, 1u },
    { ND_ACT_CMD_EMERGENCY_STOP, ND_ACT_PRIO_EMERGENCY, 0u, 1u, 0u },
};

static const nd_act_rule_t *act_rule_for(uint8_t command)
{
    size_t index;

    for (index = 0u; index < sizeof(k_act_whitelist)
                                     / sizeof(k_act_whitelist[0]); index++) {
        if (k_act_whitelist[index].command == command) {
            return &k_act_whitelist[index];
        }
    }
    return NULL;
}

int nd_act_lease_arm(nd_act_lease_t *lease, uint32_t owner, uint32_t ttl_ticks,
                     uint32_t now_tick)
{
    if ((lease == NULL) || (owner == 0u) || (ttl_ticks == 0u)
        || (ttl_ticks > 0x7FFFFFFFu)) {
        return -1;
    }
    lease->owner = owner;
    lease->ttl_ticks = ttl_ticks;
    lease->expires_tick = now_tick + ttl_ticks;
    lease->active = 1u;
    return 0;
}

int nd_act_lease_renew(nd_act_lease_t *lease, uint32_t owner,
                       uint32_t now_tick)
{
    if ((lease == NULL) || (lease->active == 0u) || (lease->owner != owner)
        || ((int32_t)(now_tick - lease->expires_tick) >= 0)) {
        return -1;
    }
    lease->expires_tick = now_tick + lease->ttl_ticks;
    return 0;
}

int nd_act_lease_valid(const nd_act_lease_t *lease, uint32_t now_tick)
{
    return (lease != NULL) && (lease->active != 0u)
           && ((int32_t)(now_tick - lease->expires_tick) < 0);
}

static int act_gate_tick(protection_t *protection, uint32_t tick)
{
    const nd_act_rule_t *rule;

    if (protection->active_cmd == ND_ACT_CMD_NONE) {
        return 0;
    }
    rule = act_rule_for(protection->active_cmd);
    if (rule == NULL) {
        protection->active_cmd = ND_ACT_CMD_NONE;
        protection->active_priority = ND_ACT_PRIO_LOW;
        protection->lease.active = 0u;
        return 0;
    }
    if ((rule->lease_required != 0u)
        && (nd_act_lease_valid(&protection->lease, tick) == 0)) {
        protection->active_cmd = ND_ACT_CMD_NONE;
        protection->active_priority = ND_ACT_PRIO_LOW;
        protection->lease.active = 0u;
        return 1;
    }
    if ((protection->active_until != 0u)
        && ((int32_t)(tick - protection->active_until) >= 0)) {
        protection->active_cmd = ND_ACT_CMD_NONE;
        protection->active_priority = ND_ACT_PRIO_LOW;
        protection->lease.active = 0u;
    }
    return 0;
}

static void act_lockout_trip(protection_t *protection)
{
    protection->lockout = 1u;
    protection->hw_trip = 1u;
    protection->active_cmd = ND_ACT_CMD_NONE;
    protection->active_priority = ND_ACT_PRIO_LOW;
    protection->lease.active = 0u;
    load_control_set_command(protection->load, ND_LOAD_REMOTE_OFF);
    protection->tripped = 1u;
}

nd_act_refusal_t protection_command(protection_t *protection, uint8_t command,
                                    const nd_act_lease_t *lease, uint32_t tick)
{
    const nd_act_rule_t *rule;

    if ((protection == NULL) || (protection->load == NULL)) {
        return ND_ACT_REFUSAL_UNKNOWN;
    }
    if (act_gate_tick(protection, tick) != 0) {
        act_lockout_trip(protection);
    }
    rule = act_rule_for(command);
    if (rule == NULL) {
        protection->refusal = ND_ACT_REFUSAL_UNKNOWN;
        return protection->refusal;
    }
    if (command == ND_ACT_CMD_TRIP_RESET) {
        nd_over_current_state_view_t view;

        nd_over_current_state_get(protection->over, &view);
        if (view.active != 0u) {
            protection->refusal = ND_ACT_REFUSAL_LOCKOUT;
            return protection->refusal;
        }
    }
    if ((protection->lockout != 0u) && (rule->allow_lockout == 0u)) {
        protection->refusal = ND_ACT_REFUSAL_LOCKOUT;
        return protection->refusal;
    }
    if ((protection->active_cmd != ND_ACT_CMD_NONE)
        && (rule->priority <= protection->active_priority)) {
        protection->refusal = ND_ACT_REFUSAL_PRIORITY;
        return protection->refusal;
    }
    if (rule->lease_required != 0u) {
        if ((lease == NULL) || (lease->active == 0u)) {
            protection->refusal = ND_ACT_REFUSAL_LEASE;
            return protection->refusal;
        }
        if (nd_act_lease_valid(lease, tick) == 0) {
            protection->refusal = ND_ACT_REFUSAL_LEASE_EXPIRED;
            return protection->refusal;
        }
    }
    protection->active_cmd = command;
    protection->active_priority = rule->priority;
    protection->active_until = rule->duration_ticks != 0u
                                   ? tick + rule->duration_ticks : 0u;
    if (rule->lease_required != 0u) {
        protection->lease = *lease;
    } else {
        protection->lease.active = 0u;
    }
    switch (command) {
    case ND_ACT_CMD_DERATE:
        load_control_set_command(protection->load,
                                 ND_LOAD_REMOTE_PRETRIP_ALLOW);
        break;
    case ND_ACT_CMD_LOAD_ON:
        load_control_set_command(protection->load, ND_LOAD_REMOTE_ON);
        protection->tripped = 0u;
        break;
    case ND_ACT_CMD_LOAD_OFF:
        load_control_set_command(protection->load, ND_LOAD_REMOTE_OFF);
        break;
    case ND_ACT_CMD_TRIP_RESET:
        protection->lockout = 0u;
        protection->hw_trip = 0u;
        protection->estop = 0u;
        protection->tripped = 0u;
        load_control_set_command(protection->load, ND_LOAD_REMOTE_OFF);
        break;
    case ND_ACT_CMD_EMERGENCY_STOP:
        act_lockout_trip(protection);
        protection->estop = 1u;
        break;
    default:
        break;
    }
    protection->refusal = ND_ACT_REFUSAL_NONE;
    return ND_ACT_REFUSAL_NONE;
}

uint8_t protection_locked_out(const protection_t *protection)
{
    return protection == NULL ? 0u : protection->lockout;
}

uint8_t protection_tripped(const protection_t *protection)
{
    return protection == NULL ? 0u : protection->tripped;
}

uint8_t protection_estop_active(const protection_t *protection)
{
    return protection == NULL ? 0u : protection->estop;
}

uint8_t protection_active_command(const protection_t *protection)
{
    return protection == NULL ? 0u : protection->active_cmd;
}

nd_act_refusal_t protection_last_refusal(const protection_t *protection)
{
    return protection == NULL ? ND_ACT_REFUSAL_UNKNOWN : protection->refusal;
}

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

    if (protection == NULL) {
        return 0;
    }
    if (act_gate_tick(protection, tick) != 0) {
        act_lockout_trip(protection);
        events |= PROTECTION_TRIPPED | PROTECTION_LOCKOUT;
    }
    rule.threshold = protection->threshold_ma;
    rule.debounce_seconds = 0u;
    transition = nd_over_current_step(protection->over, &rule, current_ma);
    if (transition == ND_EVENT_STARTED) {
        act_lockout_trip(protection);
        events |= PROTECTION_TRIPPED | PROTECTION_LOCKOUT;
    }
    {
        nd_over_current_state_view_t view;

        nd_over_current_state_get(protection->over, &view);
        if ((view.active != 0u) && (protection->lockout == 0u)) {
            act_lockout_trip(protection);
            events |= PROTECTION_TRIPPED | PROTECTION_LOCKOUT;
        }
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
