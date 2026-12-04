#include "domains/power_control/load_control/load_control.h"

#include <string.h>

struct load_control_state {
    uint8_t command;
    uint32_t alarm_minutes;
    uint32_t current_limit_minutes;
    uint32_t limit_minutes;
    uint8_t switch_on;
    uint8_t last_switch_on;
    uint8_t last_switch_known;
    uint8_t relay_do;
    uint8_t meter_clear;
    uint8_t switch_on_success;
    uint8_t switch_off_success;
    uint8_t relay_true;
    uint8_t misoperation;
};

_Static_assert(sizeof(struct load_control_state) <= LOAD_CONTROL_STORAGE_BYTES,
               "load_control_storage_t is too small");
_Static_assert(_Alignof(struct load_control_state)
                   <= _Alignof(load_control_storage_t),
               "load_control_storage_t is under-aligned");

static uint32_t magnitude(int32_t value)
{
    return value < 0 ? (uint32_t)(-(value + 1)) + 1u : (uint32_t)value;
}

load_control_state_t *load_control_init(load_control_storage_t *storage)
{
    if (storage == NULL) {
        return NULL;
    }
    memset(storage, 0, sizeof(*storage));
    load_control_state_t *state = load_control_of(storage);
    state->switch_on = 1;
    return state;
}

void load_control_set_command(load_control_state_t *state, uint8_t command)
{
    state->command = command;
}

uint8_t load_control_command(const load_control_state_t *state)
{
    return state->command;
}

void load_control_set_meter_clear(load_control_state_t *state, uint8_t meter_clear)
{
    state->meter_clear = meter_clear;
}

void load_control_set_timers(load_control_state_t *state, uint32_t alarm_minutes,
                             uint32_t current_limit_minutes, uint32_t limit_minutes)
{
    state->alarm_minutes = alarm_minutes;
    state->current_limit_minutes = current_limit_minutes;
    state->limit_minutes = limit_minutes;
}

uint32_t load_control_alarm_minutes(const load_control_state_t *state)
{
    return state->alarm_minutes;
}

uint32_t load_control_current_limit_minutes(const load_control_state_t *state)
{
    return state->current_limit_minutes;
}

uint32_t load_control_limit_minutes(const load_control_state_t *state)
{
    return state->limit_minutes;
}

uint8_t load_control_relay_true(const load_control_state_t *state)
{
    return state->relay_true;
}

void load_control_request_repeat(load_control_state_t *state)
{
    state->relay_do = 1;
}

static void tick_timers(load_control_state_t *state, const nd_load_inputs_t *inputs)
{
    if (state->alarm_minutes > 0) {
        state->alarm_minutes--;
        if (state->alarm_minutes == 0) {
            uint32_t limit = inputs->protection_current / 10;
            if (inputs->protection_current != 0 && magnitude(inputs->current) > limit) {
                state->current_limit_minutes = inputs->protection_minutes * 60;
            } else {
                state->current_limit_minutes = 0;
            }
        }
    } else if (state->current_limit_minutes > 0) {
        state->current_limit_minutes--;
        uint32_t limit = inputs->protection_current / 10;
        if (inputs->protection_current == 0 || magnitude(inputs->current) < limit) {
            state->current_limit_minutes = 0;
        }
    }

    if (state->current_limit_minutes == 0 && state->limit_minutes > 0) {
        state->limit_minutes--;
    }
}

/* Alarm forbids closing the relay; opening stays allowed. Both the remote
 * alarm flag and a pending alarm/trip delay count as alarm. */
static uint8_t close_blocked(const load_control_state_t *state, uint8_t command)
{
    return (command & ND_LOAD_REMOTE_ALARM) != 0 || state->alarm_minutes > 0;
}

void load_control_second(load_control_state_t *state, const nd_load_inputs_t *inputs,
                         nd_load_actions_t *actions)
{
    memset(actions, 0, sizeof(*actions));
    tick_timers(state, inputs);

    if (!inputs->factory_mode
        && (inputs->voltage < inputs->volt_low || inputs->voltage > inputs->volt_high)) {
        return;
    }

    uint8_t command = state->command;
    if ((command & ND_LOAD_REMOTE_ON) || command == ND_LOAD_REMOTE_NULL) {
        if ((command & ND_LOAD_REMOTE_ON)
            && ((command & ND_LOAD_REMOTE_OFF) || (command & ND_LOAD_REMOTE_ON_ALLOW))) {
            /* The manual key release is handled by the target; it clears the
             * bits before the command reaches this decision. */
        } else if (!close_blocked(state, command)) {
            state->switch_on = 1;
        }
    } else if (command & ND_LOAD_REMOTE_OFF) {
        if (state->alarm_minutes == 0 && state->current_limit_minutes == 0) {
            state->switch_on = 0;
        }
    } else if (command
               & (ND_LOAD_REMOTE_PRETRIP_DIRECT | ND_LOAD_REMOTE_PRETRIP_ALLOW)) {
        if (state->current_limit_minutes == 0) {
            state->switch_on = 0;
            if (state->limit_minutes == 0) {
                if (command & ND_LOAD_REMOTE_PRETRIP_DIRECT) {
                    if (!close_blocked(state, command)) {
                        state->switch_on = 1;
                    }
                } else if (command & ND_LOAD_REMOTE_PRETRIP_ALLOW) {
                    command |= ND_LOAD_REMOTE_ON_ALLOW;
                }
                command &= (uint8_t)~(ND_LOAD_REMOTE_PRETRIP_DIRECT
                                      | ND_LOAD_REMOTE_PRETRIP_ALLOW);
            }
        }
    } else if (command & ND_LOAD_REMOTE_ON_ALLOW) {
        /* ON_ALLOW alone waits for the key; without it nothing actuates. */
    } else if (!close_blocked(state, command)) {
        state->switch_on = 1;
    }

    if (!state->last_switch_known) {
        state->last_switch_on = state->switch_on;
        state->last_switch_known = 1;
    }

    if (state->last_switch_on != state->switch_on) {
        actions->transition = 1;
        if (state->switch_on) {
            actions->connect = 1;
            if (!state->meter_clear) {
                actions->event_switch_on = 1;
                state->switch_on_success = 1;
            }
        } else {
            actions->disconnect = 1;
            actions->event_switch_off = 1;
            state->switch_off_success = 1;
        }
        state->last_switch_on = state->switch_on;
        state->relay_do = 0;
    }
    state->meter_clear = 0;

    if (state->relay_do) {
        if (state->switch_on) {
            actions->connect = 1;
        } else {
            actions->disconnect = 1;
        }
        state->relay_do = 0;
    }

    state->command = command;
}

void load_control_feedback(load_control_state_t *state,
                           const nd_load_feedback_inputs_t *inputs,
                           nd_load_feedback_t *feedback)
{
    memset(feedback, 0, sizeof(*feedback));

    if (inputs->active_power == 0
        && inputs->relay_off_elapsed >= inputs->feedback_threshold) {
        state->relay_true = 1;
    }
    if (inputs->active_power > 0
        || inputs->relay_on_elapsed >= inputs->feedback_threshold) {
        state->relay_true = 0;
    }

    if (((state->command & ND_LOAD_REMOTE_ON_ALLOW) && state->relay_true)
        || ((state->command & ND_LOAD_REMOTE_ON) && (state->command & ND_LOAD_REMOTE_OFF))
        || inputs->suppress_feedback) {
        return;
    }

    if (state->switch_on == 0) {
        if (state->relay_true == 0 || inputs->current > (int32_t)inputs->min_current) {
            state->misoperation = 1;
        } else {
            if (state->switch_off_success) {
                feedback->event_switch_off = 1;
                state->switch_off_success = 0;
            }
            state->misoperation = 0;
        }
    } else {
        if (state->relay_true == 1) {
            state->misoperation = 1;
        } else {
            if (state->switch_on_success) {
                feedback->event_switch_on = 1;
                state->switch_on_success = 0;
            }
            state->misoperation = 0;
        }
    }

    feedback->misoperation = state->misoperation;
}
