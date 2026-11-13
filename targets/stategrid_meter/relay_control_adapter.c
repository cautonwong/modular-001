#include "targets/stategrid_meter/relay_control_adapter.h"

#include "nidavellir.h"
#include "fr_645_report.h"
#include "fr_698.h"
#include "gs_record.h"
#include "infra/boards/stategrid_single_phase/board_io.h"

#include "domain/load_control/load_control.h"
#include "infra/memory/arena.h"
#include "domain/events/legacy/events_applications.h"
#include "domain/metering/legacy/metering_applications.h"
#include "infra/boards/stategrid_single_phase/relay_config.h"
#include "kernel/legacy_control_block.h"

extern uint16_t relay_off_chk, relay_on_chk;
extern uint8_t Magnetic_hold_relay_connect(void);
extern uint8_t Magnetic_hold_relay_disconnect(void);

/* shortcut: one relay state per firmware. Move it into the target
 * composition root when the target owns instance state. */
static uint8_t state_buffer[128];
static nd_arena_t state_arena;
static load_control_state_t *control;

static load_control_state_t *relay_state(void)
{
    if (control == NULL) {
        nd_arena_init(&state_arena, state_buffer, sizeof(state_buffer));
        control = load_control_create(nd_arena_allocator(&state_arena));
    }
    return control;
}

void relay_control_second(struct instance_t *instance)
{
    struct mbase_control_block_t *mbase_cb =
        (struct mbase_control_block_t *)get_pipeline_ctx(instance, pid_meter_base);
    load_control_state_t *state = relay_state();
    nd_load_inputs_t inputs;
    nd_load_actions_t actions;
    uint8_t voltage_blocked;

    if (state == NULL) {
        return;
    }

    inputs.current = mbase_cb->current_l;
    inputs.voltage = mbase_cb->voltage_ac;
    inputs.volt_low = mbase_cb->volt_78;
    inputs.volt_high = mbase_cb->volt_120;
    inputs.protection_current = mbase_cb->I_Prot;
    inputs.protection_minutes = mbase_cb->Prot_time;
    inputs.factory_mode = mbase_cb->factor_mode;
    inputs.key_pressed = (uint8_t)nd_board_key_pressed();

    load_control_set_timers(state, mbase_cb->alarmmin, mbase_cb->imaxmin,
                            mbase_cb->limitmin);
    load_control_set_command(state, mbase_cb->sta);
    load_control_set_meter_clear(state, mbase_cb->meterclear);
    if (mbase_cb->relay_do == 0x5A) {
        load_control_request_repeat(state);
    }

    load_control_second(state, &inputs, &actions);

    mbase_cb->alarmmin = load_control_alarm_minutes(state);
    mbase_cb->imaxmin = load_control_current_limit_minutes(state);
    mbase_cb->limitmin = load_control_limit_minutes(state);
    mbase_cb->sta = load_control_command(state);

    if (actions.connect) {
        Magnetic_hold_relay_connect();
        relay_off_chk = 0;
        relay_on_chk = 0;
    }
    if (actions.disconnect) {
        Magnetic_hold_relay_disconnect();
        relay_off_chk = 0;
        relay_on_chk = 0;
    }
    if (actions.event_switch_on) {
        send_event_mesg_pro(instance, NULL, SwitchOnS, NULL, 1);
        mbase_cb->switch_on_succees = 0x5A;
    }
    if (actions.event_switch_off) {
        send_event_mesg_pro(instance, NULL, SwitchOffS, NULL, 1);
        mbase_cb->switch_off_succees = 0x5A;
    }
    if (actions.transition) {
        mbase_cb->relayerr_record = 0x5A;
        mbase_cb->relay_do = 0;
    } else if (mbase_cb->relay_do == 0x5A && (actions.connect || actions.disconnect)) {
        mbase_cb->relay_do = 0;
    }

    voltage_blocked = (uint8_t)(!inputs.factory_mode
                                && (inputs.voltage < inputs.volt_low
                                    || inputs.voltage > inputs.volt_high));
    if (!voltage_blocked) {
        mbase_cb->meterclear = 0;
    }
}

void relay_control_led(struct instance_t *instance)
{
    struct mbase_control_block_t *mbase_cb =
        (struct mbase_control_block_t *)get_pipeline_ctx(instance, pid_meter_base);
    load_control_state_t *state = relay_state();
    nd_load_feedback_inputs_t inputs;
    nd_load_feedback_t feedback;

    if (mbase_cb->Page_ID == 0xFFFF) {
        nd_board_relay_led_set(1);
        return;
    }
    if (state == NULL) {
        return;
    }

    inputs.active_power = mbase_cb->active_power;
    inputs.current = mbase_cb->current_l;
    inputs.relay_off_elapsed = relay_off_chk;
    inputs.relay_on_elapsed = relay_on_chk;
    inputs.feedback_threshold = Relay_Ck_Time;
    inputs.min_current = MIN_CURRENT;
    inputs.second_parity = instance->time.tm_sec;
    inputs.full_display = 0;

    load_control_feedback(state, &inputs, &feedback);

    mbase_cb->relay_true_sta = load_control_relay_true(state);
    if (feedback.led_on) {
        nd_board_relay_led_set(1);
    } else {
        nd_board_relay_led_set(0);
    }
    if (feedback.led_blink) {
        return;
    }

    mbase_cb->SwitchErrS_status = feedback.misoperation;

    if (feedback.event_switch_off && mbase_cb->switch_off_succees == 0x5A) {
        mbase_cb->switch_off_succees = 0;
        report_645state_judge(instance, RPT_2015_SWITCH_OFF_SUCCEES);
        report_2015state_update(instance, RPT_2015_SWITCH_OFF_SUCCEES);
    }
    if (feedback.event_switch_on && mbase_cb->switch_on_succees == 0x5A) {
        mbase_cb->switch_on_succees = 0;
        report_645state_judge(instance, RPT_2015_SWITCH_ON_SUCCEES);
        report_2015state_update(instance, RPT_2015_SWITCH_ON_SUCCEES);
    }
}
