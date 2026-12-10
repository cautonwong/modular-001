/* State Grid event pipeline: flag helpers, the event-record writer and the
 * event judges. The judges are one const descriptor table plus one loop; each
 * adapter maps the persisted meter-base view into the domain state machine. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include "components/profiles/stategrid_single/include/app_config.h"
#include "components/profiles/stategrid_single/include/event_data_port.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "domains/telemetry/events/cover_open.h"
#include "domains/telemetry/events/duration.h"
#include "domains/telemetry/events/event_id.h"
#include "domains/telemetry/events/generic.h"
#include "domains/telemetry/events/mac_suspend.h"
#include "domains/telemetry/events/neutral_current.h"
#include "domains/telemetry/events/over_current.h"
#include "domains/telemetry/events/power_event.h"
#include "domains/telemetry/events/power_off.h"
#include "domains/telemetry/events/program_list.h"
#include "domains/telemetry/events/record_capture.h"
#include "domains/telemetry/events/record_message.h"
#include "domains/telemetry/events/rtc.h"
#include "domains/telemetry/events/switch_err.h"
#include "targets/metering/stategrid_single/app/app_entry.h"
#include "targets/metering/stategrid_single/app/events/events_applications.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/protocol698/event_oad_view.h"
#include "targets/metering/stategrid_single/app/param_access.h"
static struct mbase_control_block_t *mbase_of(void *instance) {
    return nd_mb_mbase(instance);
}
uint8_t get_activeflag(void *instance, uint16_t RecordId) {
    uint8_t bit = (uint8_t)(1u << (RecordId % 8));
    return (uint8_t)(((nd_mbase_active_flag(mbase_of(instance)))[RecordId / 8] & bit) != 0);
}
void set_activeflag(void *instance, uint16_t RecordId) {
    (nd_mbase_active_flag(mbase_of(instance)))[RecordId / 8] |= (uint8_t)(1u << (RecordId % 8));
}
void clr_activeflag(void *instance, uint16_t RecordId) {
    (nd_mbase_active_flag(mbase_of(instance)))[RecordId / 8] &= (uint8_t) ~(1u << (RecordId % 8));
}
void set_recordflag(void *instance, uint16_t RecordId) {
    (nd_mbase_record_flag(mbase_of(instance)))[RecordId / 8] |= (uint8_t)(1u << (RecordId % 8));
}
void clr_recordflag(void *instance, uint16_t RecordId) {
    (nd_mbase_record_flag(mbase_of(instance)))[RecordId / 8] &= (uint8_t) ~(1u << (RecordId % 8));
}
void send_recordflag_mesg(void *instance, void *task, uint16_t RecordId, uint8_t *payload) {
    (void)task;
    (void)payload;
    set_recordflag(instance, RecordId);
    nd_record_message_send(instance, RecordId);
}
/* Positive mode starts a record, negative mode ends it, zero skips. */
void send_event_mesg_pro(void *instance, void *task, uint16_t RecordId, uint8_t *payload,
                         int mode) {
    if (mode == 1) {
        send_recordflag_mesg(instance, task, RecordId, NULL);
    } else if (mode == -1) {
        send_recordflag_mesg(instance, task, (uint16_t)(RecordId + 1), NULL);
    }
}
void record_event_no_mesg_pro(void *instance, void *task, uint16_t RecordId, uint8_t *payload,
                              int mode) {
    (void)task;
    (void)payload;
    if (mode == 1) {
        set_recordflag(instance, RecordId);
        recv_record_process(instance, RecordId, NULL);
    } else if (mode == -1) {
        set_recordflag(instance, (uint16_t)(RecordId + 1));
        recv_record_process(instance, (uint16_t)(RecordId + 1), NULL);
    }
}
void clr_event_duration(void *instance, uint16_t RecordId) {
    struct mbase_control_block_t *m = mbase_of(instance);
    switch (RecordId) {
    case OverCurrentAS:
        nd_mbase_OverCurrentAS_duration(m) = 0;
        break;
    case PowerOffS:
        nd_mbase_PowerOffS_duration(m) = 0;
        break;
    case CoverOpenS:
        nd_mbase_CoverOpenS_duration(m) = 0;
        break;
    case SwitchErrS:
        nd_mbase_SwitchErrS_duration(m) = 0;
        break;
    case PowerAbnormalS:
        nd_mbase_PowerAbnormalS_duration(m) = 0;
        break;
    case EmuErrS:
        nd_mbase_EmuErrS_duration(m) = 0;
        break;
    case RTCErrS:
        nd_mbase_RTCErrS_duration(m) = 0;
        break;
    case ZeroLineErrS:
        nd_mbase_ZeroLineErrS_duration(m) = 0;
        break;
    default:
        break;
    }
}
void clr_sequence(void *instance, uint32_t sequence_index) {
    struct mbase_control_block_t *m = mbase_of(instance);
    void *port = res_port(instance);
    uint32_t sequence = 0;
    uint16_t SeqId = (uint16_t)sequence_index;
    if ((SeqId >= MinuteFreeze1_seq) && (SeqId <= MinuteFreeze8_seq)) {
        uint32_t slot = (uint32_t)(SeqId - MinuteFreeze1_seq);
        uint32_t *seq = &(nd_mbase_minute_freeze_seq(m))[slot];
        uint32_t s_index =
            ((uint32_t)(DEV_EEPROM << 24)) + ((uint32_t)mbase_block_persistent_eprom << 16) +
            nd_mb_offset_minute_freeze_seq() + slot * 4u - nd_mb_offset_persistent_section_start();
        *seq = 0;
        nd_set_offset_port(port, s_index, (uint8_t *)seq, 4);
    } else {
        nd_set_index_port(port, sequence_index, (uint8_t *)&sequence, sizeof(sequence));
    }
}
static int clr_record_id(void *instance, uint16_t record_id) {
    struct mbase_control_block_t *m = mbase_of(instance);
    void *port = res_port(instance);
    uint8_t tmpbuf[10] = {0};
    nd_event_clear_info_t info;
    if (instance == NULL || nd_event_clear_info(instance, record_id, &info) < 0) {
        return -1;
    }
    nd_log_clean_port(port, info.save_index);
    clr_sequence(instance, info.sequence_index);
    if (info.acc_time) {
        *info.acc_time = 0;
    }
    clr_recordflag(instance, (uint16_t)info.save_index);
    if (info.event_class) {
        clr_activeflag(instance, (uint16_t)info.save_index);
        clr_event_duration(instance, (uint16_t)info.save_index);
    }
    switch (record_id) {
    case MeterWrS:
        MeterWr_obj_list_clear(instance, NULL, NULL);
        break;
    case SwitchOffS:
    case SwitchOnS:
        (void)nd_event_report_switch_cleared(instance, record_id);
        break;
    case RTCErrS: {
        uint32_t s_index = ((uint32_t)(DEV_EEPROM << 24)) +
                           ((uint32_t)mbase_block_parameter << 16) + LastBroadcastTimeERR;
        nd_set_index_port(port, s_index, &tmpbuf[0], 3);
        nd_mbase_RTCErrS_status(m) = 0;
        break;
    }
    case MeterWr645S:
        MeterWr645_obj_list_clear(instance, NULL, NULL);
        break;
    case DayFreeze:
        clr_last_bill_time(instance, LastDayFreezTime);
        break;
    case BillFreeze:
        clr_last_bill_time(instance, LastBillingTime);
        break;
    default:
        break;
    }
    return 1;
}
int clr_record(void *instance, uint32_t oad) {
    uint16_t record_id;
    if (instance == NULL || nd_event_record_id_from_oad(instance, oad, &record_id) < 0) {
        return -1;
    }
    return clr_record_id(instance, record_id);
}
static int clear_ids(void *instance, const uint16_t *ids, uint16_t num, uint8_t skip_clear_events) {
    for (uint16_t i = 0; i < num; i++) {
        if (skip_clear_events && ((ids[i] == MeterClrS) || (ids[i] == EventClrS))) {
            continue;
        }
        if (clr_record_id(instance, ids[i]) < 0) {
            return -1;
        }
    }
    return 1;
}
static const uint16_t freeze_clear_ids[] = {
    MinuteFreeze1,      MinuteFreeze2,   MinuteFreeze3, MinuteFreeze4, MinuteFreeze5, MinuteFreeze6,
    MinuteFreeze7,      MinuteFreeze8,   HourFreeze,    DayFreeze,     BillFreeze,    MonthFreeze,
    SeasonTabCutFreeze, DayTabCutFreeze, StepCutFreeze, InstantFreeze,
};
static const uint16_t event_clear_ids[] = {
    OverCurrentAS, PowerOffS,    MeterWrS,       MeterClrS,    EventClrS,   SetTimeS,
    DayTabWrS,     SeasonTabWrS, WeekTabWrS,     BillDayWrS,   CoverOpenS,  SwitchOffS,
    SwitchOnS,     HolidayWrS,   ActCombWrS,     SecretKeyWrS, SwitchErrS,  PowerAbnormalS,
    RTCErrS,       EmuErrS,      BroadcastTimeS, ZeroLineErrS, MeterWr645S,
};
int event_clr(void *instance) {
    int ret = clear_ids(instance, event_clear_ids,
                        (uint16_t)(sizeof(event_clear_ids) / sizeof(event_clear_ids[0])), 1);
    (void)nd_event_report_state_clear(instance);
    return ret;
}
int freeze_clr(void *instance) {
    return clear_ids(instance, freeze_clear_ids,
                     (uint16_t)(sizeof(freeze_clear_ids) / sizeof(freeze_clear_ids[0])), 0);
}
int meter_clr(void *instance) {
    struct mbase_control_block_t *m = mbase_of(instance);
    void *port = res_port(instance);
    const uint8_t tmpbuf[30] = {0};
    stategrid_context_t *ctx = (stategrid_context_t *)instance;
    int saved = 1;
    nd_demand_adapter_clear(ctx->demand, rtc_mktime(&ctx->time));
    if (Demand_Save_data(ctx) == 0) {
        saved = 0;
    }
    if (Energy_clr(instance) == 0) {
        saved = 0;
    }
    freeze_clr(instance);
    event_clr(instance);
    clr_record_id(instance, EventClrS);
    clr_last_bill_time(instance, LastBillingTime);
    clr_last_bill_time(instance, LastDayFreezTime);
    if (nd_mbase_factor_mode(m) == true) {
        uint32_t s_addr =
            ((uint32_t)(DEV_EEPROM << 24)) + ((uint32_t)mbase_block_parameter << 16) + Bat_UseTime;
        clr_record_id(instance, MeterClrS);
        nd_set_index_port(port, s_addr, (uint8_t *)tmpbuf, 4);
    }
    nd_mbase_disp_borrow(m) = 0;
    nd_mbase_sta(m) &= F_RemoteRelayOn;
    nd_mbase_cmd_errstate(m) = 0;
    mac_suspend_reset(instance);
    nd_mbase_password_err_cnt(m) = 0;
    nd_mbase_cmd_dostate(m) = 0;
    nd_mbase_meterclear(m) = 0x5a;
    return saved;
}
static int clr_MonthEC(void *instance) {
    if (metering_energy_clear_month(metering_energy_ledger_from_instance(instance)) != 0) {
        return 0;
    }
    Save_EC2(instance, 1);
    return 1;
}
int clr_last_bill_time(void *instance, uint32_t ID) {
    uint8_t tmpbuf[10] = {0};
    return param_set(instance, ID, tmpbuf, 6);
}
int modify_capture_clr_pro(void *instance, uint32_t oad) {
    uint16_t record_id;
    int ret;
    if (instance == NULL || nd_event_record_id_from_oad(instance, oad, &record_id) < 0) {
        return -1;
    }
    if ((record_id >= MinuteFreeze1) && (record_id <= MinuteFreeze8)) {
        uint8_t scheme = (uint8_t)(record_id - MinuteFreeze1);
        for (uint8_t i = 0; i < 8; i++) {
            ret = clr_record_id(instance, (uint16_t)(MinuteFreeze1 + (scheme | i)));
        }
    } else {
        ret = clr_record_id(instance, record_id);
    }
    return ret;
}
/* The low-power pass cannot send messages, so it writes the record directly. */
static void record_low_power(void *instance, uint16_t id) {
    nd_mbase_pd_active_flag_update(mbase_of(instance)) = 0x5A;
    recv_record_process(instance, id, NULL);
}
static void power_off_low_power(void *instance, void *task) {
    (void)task;
    struct mbase_control_block_t *m = mbase_of(instance);
    uint16_t id = PowerOffS;
    if (((stategrid_context_t *)instance)->ac_power_off_sec_cnt == 1) {
        nd_event_duration_storage_t storage;
        nd_event_duration_t *state = nd_event_duration_of(&storage);
        nd_event_duration_view_t view = {.active = get_activeflag(instance, id)};
        nd_event_duration_set(state, &view);
        if (nd_event_duration_start(state) == ND_EVENT_STARTED) {
            set_activeflag(instance, id);
            record_low_power(instance, id);
        }
    }
    if (get_activeflag(instance, id)) {
        nd_mbase_PowerOffS_time_low_power_cnt(m)++;
    }
}
static void power_abnormal_low_power(void *instance, void *task) {
    (void)task;
    struct mbase_control_block_t *m = mbase_of(instance);
    uint16_t id = PowerAbnormalS;
    if (get_activeflag(instance, id)) {
        nd_mbase_PowerAbnormalS_time_low_power_cnt(m)++;
    } else if ((nd_mbase_power_abnormal_tick(m) == 5) &&
               (nd_mbase_PowerAbnormalS_status(m) == ND_WIRE_STATUS_SET)) {
        nd_event_duration_storage_t storage;
        nd_event_duration_t *state = nd_event_duration_of(&storage);
        nd_event_duration_view_t view = {0};
        nd_event_duration_set(state, &view);
        if (nd_event_duration_start(state) == ND_EVENT_STARTED) {
            set_activeflag(instance, id);
            record_low_power(instance, id);
            nd_mbase_PowerAbnormalS_time_low_power_cnt(m)++;
        }
    }
}
static void cover_open_low_power(void *instance, void *task) {
    (void)task;
    struct mbase_control_block_t *m = mbase_of(instance);
    uint16_t id = CoverOpenS;
    if (nd_mbase_pd_cover_EndRecord_flag(m) == 0x5A) {
        return;
    }
    nd_cover_open_rule_t rule = {.debounce_seconds = 2};
    nd_cover_open_state_storage_t storage;
    nd_cover_open_state_t *state = nd_cover_open_state_of(&storage);
    nd_cover_open_state_view_t view = {
        .duration = nd_mbase_CoverOpenS_duration(m),
        .active = get_activeflag(instance, id),
        .accumulated_low_power_seconds = nd_mbase_CoverOpenS_time_low_power_cnt(m),
    };
    nd_cover_open_state_set(state, &view);
    nd_event_transition_t transition = nd_cover_open_step(
        state, &rule, (uint8_t)(nd_mbase_CoverOpenS_status(m) == ND_WIRE_STATUS_SET), 1);
    nd_cover_open_state_get(state, &view);
    nd_mbase_CoverOpenS_duration(m) = view.duration;
    nd_mbase_CoverOpenS_time_low_power_cnt(m) = view.accumulated_low_power_seconds;
    if (transition == ND_EVENT_STARTED) {
        set_activeflag(instance, id);
        record_low_power(instance, id);
    } else if (transition == ND_EVENT_ENDED) {
        clr_activeflag(instance, id);
        nd_mbase_pd_cover_EndRecord_flag(m) = 0x5A;
        record_low_power(instance, (uint16_t)(id + 1));
    }
}
static void (*const low_power_steps[])(void *, void *) = {
    power_off_low_power,
    power_abnormal_low_power,
    cover_open_low_power,
};
int event_LowPower_pro(void *instance, void *pipeline, void *mesg) {
    (void)pipeline;
    (void)mesg;
    struct mbase_control_block_t *m = mbase_of(instance);
    void *port = res_port(instance);
    nd_mbase_pd_active_flag_update(m) = 0;
    for (uint8_t i = 0; i < (uint8_t)(sizeof(low_power_steps) / sizeof(low_power_steps[0])); i++) {
        low_power_steps[i](instance, NULL);
    }
    if (nd_mbase_pd_active_flag_update(m) == 0x5A) {
        uint32_t s_index = ((uint32_t)(DEV_EEPROM << 24)) +
                           ((uint32_t)mbase_block_persistent_eprom << 16) +
                           nd_mb_offset_active_flag() - nd_mb_offset_persistent_section_start();
        nd_set_offset_port(port, s_index, (uint8_t *)&(nd_mbase_active_flag(m))[0], 50);
    }
    return true;
}
int event_poweroff_save(void *instance, void *pipeline, void *mesg) {
    (void)pipeline;
    (void)mesg;
    nd_mbase_pd_cover_EndRecord_flag(mbase_of(instance)) = 0;
    return 1;
}
typedef struct {
    uint16_t record_id;
    nd_event_transition_t (*step)(struct mbase_control_block_t *, uint8_t);
} event_desc_t;

static nd_event_transition_t step_over_current(struct mbase_control_block_t *m, uint8_t active) {
    nd_over_current_rule_t rule = {
        .threshold = nd_mbase_OverCurrent_threshold(m) / 10,
        .debounce_seconds = nd_mbase_OverCurrent_duration_para(m),
    };
    nd_over_current_state_storage_t storage;
    nd_over_current_state_t *state = nd_over_current_state_of(&storage);
    nd_over_current_state_view_t view = {
        .duration = nd_mbase_OverCurrentAS_duration(m),
        .active = active,
        .accumulated_seconds = nd_mbase_OverCurrentAS_acc_time(m),
    };
    nd_over_current_state_set(state, &view);
    nd_event_transition_t result = nd_over_current_step(state, &rule, nd_mbase_current_l(m));
    nd_over_current_state_get(state, &view);
    nd_mbase_OverCurrentAS_duration(m) = view.duration;
    nd_mbase_OverCurrentAS_acc_time(m) = view.accumulated_seconds;
    return result;
}

static nd_event_transition_t step_neutral_current(struct mbase_control_block_t *m, uint8_t active) {
    nd_neutral_current_rule_t rule = {
        .minimum_current = nd_mbase_ZeroLineErrS_Current_threshold(m) / 10,
        .rate_threshold = nd_mbase_ZeroLineErrS_rate_threshold(m),
        .debounce_seconds = nd_mbase_ZeroLineErrS_duration_para(m),
    };
    nd_neutral_current_state_storage_t storage;
    nd_neutral_current_state_t *state = nd_neutral_current_state_of(&storage);
    nd_neutral_current_state_view_t view = {
        .duration = nd_mbase_ZeroLineErrS_duration(m),
        .active = active,
        .accumulated_seconds = nd_mbase_ZeroLineErrS_acc_time(m),
    };
    nd_neutral_current_state_set(state, &view);
    nd_event_transition_t result =
        nd_neutral_current_step(state, &rule, nd_mbase_current_l(m), nd_mbase_current_n(m));
    nd_neutral_current_state_get(state, &view);
    nd_mbase_ZeroLineErrS_duration(m) = view.duration;
    nd_mbase_ZeroLineErrS_acc_time(m) = view.accumulated_seconds;
    return result;
}

static nd_event_transition_t step_power_off(struct mbase_control_block_t *m, uint8_t active) {
    uint32_t voltages[1] = {nd_mbase_voltage_ac(m)};
    nd_power_off_rule_t rule = {.debounce_seconds = 4};
    nd_power_off_state_storage_t storage;
    nd_power_off_state_t *state = nd_power_off_state_of(&storage);
    nd_power_off_state_view_t view = {
        .duration = nd_mbase_PowerOffS_duration(m),
        .active = active,
        .accumulated_seconds = nd_mbase_PowerOffS_acc_time(m),
        .accumulated_low_power_seconds = 0,
    };
    nd_power_off_state_set(state, &view);
    nd_event_transition_t result =
        nd_power_off_step(state, &rule, voltages, 1, nd_mbase_volt_60(m), 0);
    nd_power_off_state_get(state, &view);
    nd_mbase_PowerOffS_duration(m) = view.duration;
    nd_mbase_PowerOffS_acc_time(m) = view.accumulated_seconds;
    return result;
}

static nd_event_transition_t step_cover_open(struct mbase_control_block_t *m, uint8_t active) {
    nd_cover_open_rule_t rule = {.debounce_seconds = 2};
    nd_cover_open_state_storage_t storage;
    nd_cover_open_state_t *state = nd_cover_open_state_of(&storage);
    nd_cover_open_state_view_t view = {
        .duration = nd_mbase_CoverOpenS_duration(m),
        .active = active,
        .accumulated_seconds = nd_mbase_CoverOpenS_acc_time(m),
        .accumulated_low_power_seconds = 0,
    };
    nd_cover_open_state_set(state, &view);
    nd_event_transition_t result = nd_cover_open_step(
        state, &rule, (uint8_t)(nd_mbase_CoverOpenS_status(m) == ND_WIRE_STATUS_SET), 0);
    nd_cover_open_state_get(state, &view);
    nd_mbase_CoverOpenS_duration(m) = view.duration;
    nd_mbase_CoverOpenS_acc_time(m) = view.accumulated_seconds;
    return result;
}

static nd_event_transition_t step_switch_err(struct mbase_control_block_t *m, uint8_t active) {
    nd_switch_err_state_storage_t storage;
    nd_switch_err_state_t *state = nd_switch_err_state_of(&storage);
    nd_switch_err_state_view_t view = {
        .duration = nd_mbase_SwitchErrS_duration(m),
        .active = active,
        .accumulated_seconds = nd_mbase_SwitchErrS_acc_time(m),
    };
    nd_switch_err_state_set(state, &view);
    nd_event_transition_t result = nd_switch_err_step(
        state, 3, nd_mbase_SwitchErrS_status(m), (uint8_t)(nd_mbase_relayerr_record(m) != 0x5A));
    nd_switch_err_state_get(state, &view);
    nd_mbase_SwitchErrS_duration(m) = view.duration;
    nd_mbase_SwitchErrS_acc_time(m) = view.accumulated_seconds;
    if (result != ND_EVENT_NONE) {
        nd_mbase_relayerr_record(m) = 0;
    }
    return result;
}

static nd_event_transition_t step_emu_err(struct mbase_control_block_t *m, uint8_t active) {
    nd_generic_event_state_storage_t storage;
    nd_generic_event_state_t *state = nd_generic_event_state_of(&storage);
    nd_generic_event_view_t view = {
        .duration = nd_mbase_EmuErrS_duration(m),
        .active = active,
        .accumulated_seconds = nd_mbase_EmuErrS_acc_time(m),
    };
    nd_generic_event_set(state, &view);
    nd_event_transition_t result =
        nd_generic_event_step(state, nd_mbase_EmuErrS_duration_para(m),
                              (uint8_t)(nd_mbase_EmuErrS_status(m) == ND_WIRE_STATUS_SET));
    nd_generic_event_get(state, &view);
    nd_mbase_EmuErrS_duration(m) = view.duration;
    nd_mbase_EmuErrS_acc_time(m) = view.accumulated_seconds;
    return result;
}

static nd_event_transition_t step_rtc_err(struct mbase_control_block_t *m, uint8_t active) {
    nd_event_duration_storage_t storage;
    nd_event_duration_t *state = nd_event_duration_of(&storage);
    nd_event_duration_view_t view = {
        .duration = nd_mbase_RTCErrS_duration(m),
        .active = active,
    };
    nd_event_duration_set(state, &view);
    nd_event_transition_t result = nd_event_duration_step(state, 0, nd_mbase_RTCErrS_status(m));
    nd_event_duration_get(state, &view);
    nd_mbase_RTCErrS_duration(m) = view.duration;
    return result;
}

static const event_desc_t event_table[] = {
    {OverCurrentAS, step_over_current},
    {PowerOffS, step_power_off},
    {SwitchErrS, step_switch_err},
    {ZeroLineErrS, step_neutral_current},
    {CoverOpenS, step_cover_open},
    {RTCErrS, step_rtc_err},
    {EmuErrS, step_emu_err},
};
int event_pro(void *instance, void *pipeline, void *mesg) {
    (void)mesg;
    struct mbase_control_block_t *m = mbase_of(instance);
    for (uint8_t i = 0; i < (uint8_t)(sizeof(event_table) / sizeof(event_table[0])); i++) {
        uint16_t id = event_table[i].record_id;
        nd_event_transition_t r = event_table[i].step(m, get_activeflag(instance, id));
        if (r == ND_EVENT_STARTED) {
            set_activeflag(instance, id);
        } else if (r == ND_EVENT_ENDED) {
            clr_activeflag(instance, id);
        }
        if (r != ND_EVENT_NONE) {
            send_event_mesg_pro(instance, pipeline, id, NULL, (int)r);
        }
    }
    (void)nd_event_report_poll(instance);
    return 1;
}
static const struct {
    uint16_t id;
    uint8_t uses_poweron;
} power_grid_close_ids[] = {
    {OverCurrentAS, 0}, {SwitchErrS, 0}, {EmuErrS, 0}, {ZeroLineErrS, 0}, {PowerAbnormalS, 1},
};
int event_PowerOn_pro(void *instance, void *pipeline, void *mesg) {
    (void)pipeline;
    (void)mesg;
    struct mbase_control_block_t *m = mbase_of(instance);
    struct record_storage_id_info_t info;
    uint8_t payload[20] = {0};
    (void)nd_event_active_report_clear(instance);
    for (uint8_t i = 0;
         i < (uint8_t)(sizeof(power_grid_close_ids) / sizeof(power_grid_close_ids[0])); i++) {
        uint16_t id = power_grid_close_ids[i].id;
        if (nd_event_record_slot(instance, id, &info.save_index) < 0) {
            continue;
        }
        struct tm *when = power_grid_close_ids[i].uses_poweron
                              ? &((stategrid_context_t *)instance)->time
                              : &nd_mbase_powerdown_tm(m);
        if (!get_activeflag(instance, id)) {
            continue;
        }
        if (nd_event_close_payload(instance, when, payload, sizeof(payload)) < 0) {
            continue;
        }
        clr_activeflag(instance, id);
        clr_event_duration(instance, id);
        recv_record_process(instance, (uint16_t)(id + 1), payload);
    }
    nd_event_power_resume_state_storage_t storage;
    nd_event_power_resume_state_t *resume = nd_event_power_resume_state_of(&storage);
    nd_event_power_resume_view_t view = {
        .power_off_acc = nd_mbase_PowerOffS_acc_time(m),
        .power_off_low = nd_mbase_PowerOffS_time_low_power_cnt(m),
        .cover_open_acc = nd_mbase_CoverOpenS_acc_time(m),
        .cover_open_low = nd_mbase_CoverOpenS_time_low_power_cnt(m),
        .power_abnormal_acc = nd_mbase_PowerAbnormalS_acc_time(m),
        .power_abnormal_low = nd_mbase_PowerAbnormalS_time_low_power_cnt(m),
    };
    nd_event_power_resume_set(resume, &view);
    nd_event_power_resume(resume);
    nd_event_power_resume_get(resume, &view);
    nd_mbase_PowerOffS_acc_time(m) = view.power_off_acc;
    nd_mbase_CoverOpenS_acc_time(m) = view.cover_open_acc;
    nd_mbase_PowerAbnormalS_acc_time(m) = view.power_abnormal_acc;
    nd_mbase_PowerOffS_time_low_power_cnt(m) = view.power_off_low;
    nd_mbase_CoverOpenS_time_low_power_cnt(m) = view.cover_open_low;
    nd_mbase_PowerAbnormalS_time_low_power_cnt(m) = view.power_abnormal_low;
    return true;
}
static int read_record_capture(void *instance, uint8_t *databuf, uint32_t *CaptureList,
                               uint8_t mode, uint16_t *remain_size, uint16_t record_id,
                               uint32_t save_index, uint8_t *payload) {
    void *port = res_port(instance);
    uint8_t *p = databuf;
    struct circular_info_t circular_info = {0};
    if (CaptureList == NULL) {
        return 0;
    }
    if (mode == ND_RECORD_CAPTURE_END_MODE) {
        if (nd_log_output_port(port, save_index, p, 1, &circular_info) < 0 ||
            circular_info.valid_num == 0) {
            return -1;
        }
        circular_info.curr_num = circular_info.valid_num - 1;
        if (nd_log_output_port(port, save_index, p, circular_info.unit_size, &circular_info) < 0) {
            return -1;
        }
    }
    for (uint8_t i = 0; i < CaptureList[0]; i++) {
        int ret = nd_event_capture_value(instance, record_id, CaptureList[1 + i], mode, payload, p,
                                         *remain_size);
        if (ret < 0) {
            return -1;
        }
        p += ret;
        *remain_size -= (uint16_t)ret;
    }
    return (int)(p - databuf);
}
int recv_record_process(void *instance, uint16_t record_id, uint8_t *payload) {
    stategrid_context_t *sg = instance;
    void *port = res_port(instance);
    uint8_t *data_buff;
    uint16_t remain_size = (uint16_t)STG_EVENT_RECORD_MAX;
    uint32_t *CaptureList;
    uint32_t save_index = 0;
    uint8_t mode = ND_RECORD_CAPTURE_START_MODE;
    uint8_t report_update = 0;
    if (instance == NULL) {
        return 0;
    }
    data_buff = sg->work.work.record.data;
    CaptureList = sg->work.work.record.captures;
    memset(data_buff, 0, STG_EVENT_RECORD_MAX);
    memset(CaptureList, 0, STG_EVENT_CAPTURE_SLOTS * sizeof(uint32_t));
    if (nd_event_record_mode(instance, record_id, &mode) < 0) {
        return 0;
    }
    if (nd_event_record_slot(instance, record_id, &save_index) < 0) {
        return -1;
    }
    (void)nd_event_capture_list(instance, record_id, CaptureList,
                                (uint8_t)STG_EVENT_CAPTURE_SLOTS);
    int captured = read_record_capture(instance, data_buff, CaptureList, mode, &remain_size,
                                       record_id, save_index, payload);
    if (captured < 0) {
        return -1;
    }
    if (mode != ND_RECORD_CAPTURE_END_MODE) {
        (void)nd_event_sequence_next(instance, record_id, (data_buff + 1));
    }
    if (mode == ND_RECORD_CAPTURE_END_MODE) {
        nd_log_append_revise_port(port, save_index, data_buff, 0, (uint16_t)captured);
    } else {
        nd_log_append_port(port, save_index, data_buff, (uint16_t)captured);
    }
    if (((mode == ND_RECORD_CAPTURE_START_MODE) || (mode == ND_RECORD_CAPTURE_END_MODE)) &&
        (record_id != MeterWrR) && (record_id != MeterWr645S) && (record_id != MeterWr645R)) {
        report_update = 1;
    }
    if (report_update) {
        (void)nd_event_report_commit_post(instance, record_id);
    }
    if (BillFreeze == record_id) {
        struct mbase_control_block_t *m = mbase_of(instance);
        if (nd_mbase_first_MbillDay_flag(m) == 0x5A) {
            clr_MonthEC(instance);
            nd_mbase_first_MbillDay_flag(m) = 0;
        }
    }
    clr_recordflag(instance, record_id);
    return 1;
}
int sync_data_event(void *instance, uint16_t record_id) {
    uint8_t payload[100] = {0};
    recv_record_process(instance, record_id, payload);
    return 0;
}
/* Programming lists: the two variants differ only in the stored block, the
 * record id and the set-time object matcher. */
typedef struct {
    uint16_t list_id;
    uint16_t record_id;
    uint8_t (*sets_time)(uint32_t);
} program_list_t;
static const program_list_t program_lists[] = {
    {MeterWr_List, MeterWrS, nd_program_list_sets_time_698},
    {MeterWr645_List, MeterWr645S, nd_program_list_sets_time_645},
};
static int program_list_clear(void *instance, const program_list_t *list) {
    uint8_t tempbuf[52];
    memset(tempbuf, 0xff, sizeof(tempbuf));
    tempbuf[0] = 0x01;
    tempbuf[1] = 0;
    return param_set(instance, list->list_id, tempbuf, sizeof(tempbuf));
}
static int program_list_add(void *instance, void *task, void *mesg, const program_list_t *list,
                            uint32_t oad, uint8_t tag) {
    struct mbase_control_block_t *m = mbase_of(instance);
    uint8_t payload[100];
    uint8_t tempbuf[52];
    memset(tempbuf, 0, sizeof(tempbuf));
    if (param_get(instance, list->list_id, tempbuf, sizeof(tempbuf)) < 0) {
        program_list_clear(instance, list);
        tempbuf[0] = 0x01;
        tempbuf[1] = 0;
    }
    tempbuf[1] = nd_program_list_insert_count(tempbuf[1]);
    ndv_memcopy(&tempbuf[7], &tempbuf[2], sizeof(tempbuf) - 7);
    tempbuf[2] = tag;
    uint32_to_buf_msb(oad, tempbuf + 3);
    uint8_t first = nd_program_list_is_first(tempbuf[1]);
    tempbuf[1]++;
    int ret = param_set(instance, list->list_id, tempbuf, sizeof(tempbuf));
    if (first) {
        nd_mbase_MeterWr_SetTime_flag(m) = list->sets_time(oad) ? 0x5A : 0;
        record_event_no_mesg_pro(instance, task, list->record_id, payload, 1);
    } else {
        record_event_no_mesg_pro(instance, task, list->record_id, payload, -1);
    }
    return ret < 0 ? ret : 1;
}
int MeterWr_obj_list_clear(void *instance, void *task, void *mesg) {
    (void)task;
    (void)mesg;
    return program_list_clear(instance, &program_lists[0]);
}
int MeterWr_obj_list_add(void *instance, void *task, void *mesg, uint32_t oad, uint8_t tag) {
    return program_list_add(instance, task, mesg, &program_lists[0], oad, tag);
}
int MeterWr645_obj_list_clear(void *instance, void *task, void *mesg) {
    (void)task;
    (void)mesg;
    return program_list_clear(instance, &program_lists[1]);
}
int MeterWr645_obj_list_add(void *instance, void *task, void *mesg, uint32_t oad, uint8_t tag) {
    return program_list_add(instance, task, mesg, &program_lists[1], oad, tag);
}
int trigger_MeterWr645_record(void *instance, uint32_t DI645, uint8_t tag) {
    struct mbase_control_block_t *m = mbase_of(instance);
    if (nd_mbase_factor_mode(m) || (DI645 == 0xA8000100)) {
        return 1;
    }
    MeterWr645_obj_list_add(instance, NULL, NULL, DI645, 0);
    if (nd_mbase_metertype(m) & F_Password_En) {
        MeterWr645_obj_list_clear(instance, NULL, NULL);
    }
    return 0;
}
static void mac_view_from_mbase(struct mbase_control_block_t *m,
                                nd_mac_suspend_state_view_t *view) {
    *view = (nd_mac_suspend_state_view_t){
        .error_count = nd_mbase_mac_err_cnt(m),
        .suspended = nd_mbase_mac_suspend_state(m),
        .suspend_date_set = (uint8_t)(nd_mbase_mac_suspend_date(m)[0] != 0),
        .suspend_day = nd_mbase_mac_suspend_date(m)[0],
        .suspend_month = nd_mbase_mac_suspend_date(m)[1],
        .suspend_year = (uint16_t)(nd_mbase_mac_suspend_date(m)[2] + 1900),
    };
}
static void mac_view_to_mbase(struct mbase_control_block_t *m,
                              const nd_mac_suspend_state_view_t *view) {
    nd_mbase_mac_err_cnt(m) = (uint8_t)view->error_count;
    nd_mbase_mac_suspend_state(m) = view->suspended;
    if (view->suspend_date_set) {
        nd_mbase_mac_suspend_date(m)[0] = view->suspend_day;
        nd_mbase_mac_suspend_date(m)[1] = view->suspend_month;
        nd_mbase_mac_suspend_date(m)[2] = (uint8_t)(view->suspend_year - 1900);
    }
}
static void now_datetime(void *instance, nd_datetime_t *now) {
    struct tm *time = &((stategrid_context_t *)instance)->time;
    now->second = (uint8_t)time->tm_sec;
    now->minute = (uint8_t)time->tm_min;
    now->hour = (uint8_t)time->tm_hour;
    now->day = (uint8_t)time->tm_mday;
    now->month = (uint8_t)(time->tm_mon + 1);
    now->year = (uint16_t)(time->tm_year + 1900);
}
void mac_err_cnt_add(void *instance) {
    struct mbase_control_block_t *m = mbase_of(instance);
    nd_mac_suspend_state_t *state =
        nd_mac_suspend_state_of(&((stategrid_context_t *)instance)->mac_suspend);
    nd_mac_suspend_state_view_t view;
    nd_datetime_t now;
    now_datetime(instance, &now);
    mac_view_from_mbase(m, &view);
    nd_mac_suspend_state_set(state, &view);
    nd_mac_suspend_add(state, 200, &now);
    nd_mac_suspend_state_get(state, &view);
    mac_view_to_mbase(m, &view);
}
void mac_suspend_reset(void *instance) {
    struct mbase_control_block_t *m = mbase_of(instance);
    nd_mac_suspend_state_t *state =
        nd_mac_suspend_state_of(&((stategrid_context_t *)instance)->mac_suspend);
    nd_mac_suspend_state_view_t view = {0};
    nd_mbase_mac_suspend_state(m) = false;
    nd_mbase_mac_suspend_date(m)[0] = 0;
    nd_mbase_mac_suspend_date(m)[1] = 0;
    nd_mbase_mac_suspend_date(m)[2] = 0;
    nd_mbase_mac_err_cnt(m) = 0;
    nd_mac_suspend_state_set(state, &view);
}
void mac_suspend_sec_pro(void *instance, void *task) {
    (void)task;
    struct mbase_control_block_t *m = mbase_of(instance);
    nd_mac_suspend_state_t *state =
        nd_mac_suspend_state_of(&((stategrid_context_t *)instance)->mac_suspend);
    nd_mac_suspend_state_view_t view;
    nd_datetime_t now;
    now_datetime(instance, &now);
    mac_view_from_mbase(m, &view);
    nd_mac_suspend_state_set(state, &view);
    if (nd_mac_suspend_step(state, 200, &now)) {
        nd_mbase_password_err_cnt(m) = 0;
    }
    nd_mac_suspend_state_get(state, &view);
    mac_view_to_mbase(m, &view);
}
static void tm_to_datetime(const struct tm *t, nd_datetime_t *d) {
    d->second = (uint8_t)t->tm_sec;
    d->minute = (uint8_t)t->tm_min;
    d->hour = (uint8_t)t->tm_hour;
    d->day = (uint8_t)t->tm_mday;
    d->month = (uint8_t)(t->tm_mon + 1);
    d->year = (uint16_t)(t->tm_year + 1900);
}
static void datetime_to_tm(const nd_datetime_t *d, struct tm *t) {
    t->tm_sec = d->second;
    t->tm_min = d->minute;
    t->tm_hour = d->hour;
    t->tm_mday = d->day;
    t->tm_mon = (int)(d->month - 1);
    t->tm_year = (int)(d->year - 1900);
}
static void set_default_rtc(struct tm *t) {
    nd_datetime_t value;
    nd_rtc_default_datetime(&value);
    datetime_to_tm(&value, t);
}
static void tm_to_mcu_rtc_bcd(struct tm t, uint8_t *des) {
    nd_datetime_t value;
    tm_to_datetime(&t, &value);
    nd_calendar_to_rtc_bcd(&value, des);
    des[6] = nd_calendar_weekday(value.day, value.month, value.year);
}
int save_RtcBat_work_time(void *instance) {
    struct mbase_control_block_t *m = mbase_of(instance);
    uint32_t batTime = 0;
    (void)param_get(instance, Bat_UseTime, &batTime, 4);
    batTime += nd_mbase_battery_used_time_cnt(m);
    (void)param_set(instance, Bat_UseTime, &batTime, 4);
    nd_mbase_battery_used_time_cnt(m) = 0;
    return 0;
}
int rtc_check_poweron(void *instance) {
    struct mbase_control_block_t *m = mbase_of(instance);
    struct tm *now = &((stategrid_context_t *)instance)->time;
    uint8_t buffer[8] = {0}, temp[8] = {0}, settimebuf[8] = {0};
    struct tm temp_tm = nd_mbase_powerdown_tm(m);
    if (false == rtc_tm_valid(&temp_tm)) {
        set_default_rtc(&temp_tm);
    }
    if (!nd_rtc_poweron_fault((uint8_t)(rtc_tm_valid(now) ? 1 : 0), rtc_mktime(now),
                              rtc_mktime(&temp_tm))) {
        return 1;
    }
    record_rollback_after_set_time(instance, 0x5A);
    rtc_format_change_from_tm(now, temp);
    mem_swap_cpy(&buffer[0], &temp[0], 7);
    (void)param_set(instance, BeforSetT_Time, buffer, 7);
    rtc_format_change_from_tm(&temp_tm, temp);
    mem_swap_cpy(&buffer[0], &temp[0], 7);
    (void)param_set(instance, AfterSetT_Time, buffer, 7);
    record_rollback_after_set_time(instance, 0);
    tm_to_mcu_rtc_bcd(temp_tm, settimebuf);
    write_mcu_rtc(0, settimebuf, 7);
    read_mcu_rtc(0x00, now);
    nd_mbase_RTCErrS_status(m) = 1;
    clr_last_bill_time(instance, LastBillingTime);
    clr_last_bill_time(instance, LastDayFreezTime);
    return -1;
}
void write_powerdown_time(void *instance) {
    struct mbase_control_block_t *m = mbase_of(instance);
    uint32_t addr = ((uint32_t)(DEV_EEPROM << 24)) +
                    ((uint32_t)mbase_block_persistent_eprom << 16) +
                    nd_mbase_offset_powerdown_tm() - nd_mbase_offset_persistent_section_start();
    nd_mbase_powerdown_tm(m) = ((stategrid_context_t *)instance)->time;
    nd_set_offset_port(res_port(instance), addr, (uint8_t *)&nd_mbase_powerdown_tm(m),
                       sizeof(struct tm));
}
void updata_powerdown_time(void *instance) {
    nd_datetime_t now;
    tm_to_datetime(&((stategrid_context_t *)instance)->time, &now);
    if (nd_rtc_snapshot_due(&now)) {
        write_powerdown_time(instance);
    }
}
