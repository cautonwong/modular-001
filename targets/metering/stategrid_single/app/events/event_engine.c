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
#include "components/profiles/stategrid_single/protocol698/factory_cfg.h"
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
#include "targets/metering/stategrid_single/app/metering_energy_adapter.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/protocol698/event_oad_view.h"
#include "targets/metering/stategrid_single/app/param_access.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"

static struct mbase_control_block_t *mbase_of(void *instance)
{
    return ((stategrid_context_t *)instance)->mbase;
}

static __attribute__((noinline)) uint8_t *flag_byte(void *instance, uint16_t id, int record)
{
    struct mbase_control_block_t *m = mbase_of(instance);
    uint8_t *flags = record ? nd_mbase_record_flag(m) : nd_mbase_active_flag(m);
    return &flags[id >> 3];
}

static __attribute__((noinline)) void flag_change(void *instance, uint16_t id, int record, int set)
{
    uint8_t *byte = flag_byte(instance, id, record);
    uint8_t bit = (uint8_t)(1u << (id & 7u));
    *byte = set ? (uint8_t)(*byte | bit) : (uint8_t)(*byte & ~bit);
}

uint8_t get_activeflag(void *instance, uint16_t RecordId)
{
    return (uint8_t)((*flag_byte(instance, RecordId, 0) >> (RecordId & 7u)) & 1u);
}

void set_activeflag(void *instance, uint16_t RecordId)
{
    flag_change(instance, RecordId, 0, 1);
}

void clr_activeflag(void *instance, uint16_t RecordId)
{
    flag_change(instance, RecordId, 0, 0);
}

void set_recordflag(void *instance, uint16_t RecordId)
{
    flag_change(instance, RecordId, 1, 1);
}

void clr_recordflag(void *instance, uint16_t RecordId)
{
    flag_change(instance, RecordId, 1, 0);
}

static uint32_t persistent_addr(uint32_t offset)
{
    return ((uint32_t)(DEV_EEPROM << 24)) +
           ((uint32_t)mbase_block_persistent_eprom << 16) +
           offset - nd_mbase_offset_persistent_section_start();
}

void send_recordflag_mesg(void *instance, void *task, uint16_t RecordId,
                          uint8_t *payload)
{
    (void)task;
    (void)payload;
    set_recordflag(instance, RecordId);
    nd_record_message_send(instance, RecordId);
}

static uint16_t mode_id(uint16_t id, int mode)
{
    return (mode == 1) ? id : (mode == -1 ? (uint16_t)(id + 1) : 0);
}

void send_event_mesg_pro(void *instance, void *task, uint16_t RecordId,
                         uint8_t *payload, int mode)
{
    uint16_t id = mode_id(RecordId, mode);
    if (id != 0) {
        send_recordflag_mesg(instance, task, id, NULL);
    }
}

void record_event_no_mesg_pro(void *instance, void *task, uint16_t RecordId,
                              uint8_t *payload, int mode)
{
    (void)task;
    (void)payload;
    uint16_t id = mode_id(RecordId, mode);
    if (id != 0) {
        set_recordflag(instance, id);
        recv_record_process(instance, id, NULL);
    }
}

static __attribute__((noinline)) void clr_sequence(void *instance, uint32_t sequence_index)
{
    struct mbase_control_block_t *m = mbase_of(instance);
    void *port = res_port(instance);
    uint16_t seq = (uint16_t)sequence_index;
    uint32_t slot = (uint32_t)(seq - MinuteFreeze1_seq);
    if (slot <= 7u) {
        uint32_t *seq_ptr = &nd_mbase_minute_freeze_seq(m)[slot];
        *seq_ptr = 0;
        nd_set_offset_port(port,
                           persistent_addr(nd_mbase_offset_minute_freeze_seq() + slot * 4u),
                           (uint8_t *)seq_ptr, 4);
    } else {
        uint32_t sequence = 0;
        nd_set_index_port(port, sequence_index, (uint8_t *)&sequence,
                          sizeof(sequence));
    }
}

typedef struct {
    uint16_t list_id;
    uint16_t record_id;
    uint8_t (*sets_time)(uint32_t);
} program_list_t;

static const program_list_t program_lists[] = {
    {MeterWr_List, MeterWrS, nd_program_list_sets_time_698},
    {MeterWr645_List, MeterWr645S, nd_program_list_sets_time_645},
};

static int program_list_clear(void *instance, const program_list_t *list)
{
    uint8_t tempbuf[52];
    memset(tempbuf, 0xff, sizeof(tempbuf));
    tempbuf[0] = 0x01;
    tempbuf[1] = 0;
    return param_set(instance, list->list_id, tempbuf, sizeof(tempbuf));
}

static int clr_record_id(void *instance, uint16_t record_id)
{
    void *port = res_port(instance);
    nd_event_clear_info_t info;
    if (instance == NULL || nd_event_clear_info(instance, record_id, &info) < 0) {
        return -1;
    }
    struct mbase_control_block_t *m = mbase_of(instance);
    nd_log_clean_port(port, info.save_index);
    clr_sequence(instance, info.sequence_index);
    if (info.acc_time) {
        *info.acc_time = 0;
    }
    uint16_t id = (uint16_t)info.save_index;
    uint8_t bit = (uint8_t)(1u << (id & 7u));
    *flag_byte(instance, id, 1) &= (uint8_t)~bit;
    if (info.event_class) {
        *flag_byte(instance, id, 0) &= (uint8_t)~bit;
        clr_event_duration(instance, id);
    }
    if (record_id == MeterWrS || record_id == MeterWr645S) {
        (void)program_list_clear(instance, &program_lists[record_id == MeterWr645S]);
    } else if ((uint16_t)(record_id - SwitchOffS) <= 1u) {
        (void)nd_event_report_switch_cleared(instance, record_id);
    } else if (record_id == RTCErrS) {
        (void)param_set(instance, LastBroadcastTimeERR, init_zero_pool, 3);
        nd_mbase_RTCErrS_status(m) = 0;
    } else if ((uint16_t)(record_id - DayFreeze) <= 1u) {
        clr_last_bill_time(instance, record_id == DayFreeze
                                         ? LastDayFreezTime : LastBillingTime);
    }
    return 1;
}

int clr_record(void *instance, uint32_t oad)
{
    uint16_t record_id;
    if (instance == NULL ||
        nd_event_record_id_from_oad(instance, oad, &record_id) < 0) {
        return -1;
    }
    return clr_record_id(instance, record_id);
}

static __attribute__((noinline)) int clear_ids(void *instance, const uint16_t *ids, uint16_t num,
                     uint8_t skip_clear_events)
{
    for (uint16_t i = 0; i < num; i++) {
        if (skip_clear_events &&
            ((ids[i] == MeterClrS) || (ids[i] == EventClrS))) {
            continue;
        }
        if (clr_record_id(instance, ids[i]) < 0) {
            return -1;
        }
    }
    return 1;
}

static const uint16_t freeze_clear_ids[] = {
    MinuteFreeze1, MinuteFreeze2, MinuteFreeze3, MinuteFreeze4,
    MinuteFreeze5, MinuteFreeze6, MinuteFreeze7, MinuteFreeze8,
    HourFreeze, DayFreeze, BillFreeze, MonthFreeze, SeasonTabCutFreeze,
    DayTabCutFreeze, StepCutFreeze, InstantFreeze,
};
static const uint16_t event_clear_ids[] = {
    OverCurrentAS, PowerOffS, MeterWrS, MeterClrS, EventClrS, SetTimeS,
    DayTabWrS, SeasonTabWrS, WeekTabWrS, BillDayWrS, CoverOpenS, SwitchOffS,
    SwitchOnS, HolidayWrS, ActCombWrS, SecretKeyWrS, SwitchErrS,
    PowerAbnormalS, RTCErrS, EmuErrS, BroadcastTimeS, ZeroLineErrS,
    MeterWr645S,
};

int event_clr(void *instance)
{
    int ret = clear_ids(instance, event_clear_ids, (uint16_t)(sizeof(event_clear_ids) / sizeof(event_clear_ids[0])), 1);
    (void)nd_event_report_state_clear(instance);
    return ret;
}

int freeze_clr(void *instance)
{
    return clear_ids(instance, freeze_clear_ids, (uint16_t)(sizeof(freeze_clear_ids) / sizeof(freeze_clear_ids[0])), 0);
}

int meter_clr(void *instance)
{
    struct mbase_control_block_t *m = mbase_of(instance);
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
        clr_record_id(instance, MeterClrS);
        (void)param_set(instance, Bat_UseTime, init_zero_pool, 4);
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

int clr_last_bill_time(void *instance, uint32_t ID)
{
    return param_set(instance, ID, init_zero_pool, 6);
}

int modify_capture_clr_pro(void *instance, uint32_t oad)
{
    uint16_t record_id;
    int ret;
    if (instance == NULL ||
        nd_event_record_id_from_oad(instance, oad, &record_id) < 0) {
        return -1;
    }
    if ((record_id >= MinuteFreeze1) && (record_id <= MinuteFreeze8)) {
        uint8_t scheme = (uint8_t)(record_id - MinuteFreeze1);
        for (uint8_t i = 0; i < 8; i++) {
            ret = clr_record_id(instance,
                                (uint16_t)(MinuteFreeze1 + (scheme | i)));
        }
    } else {
        ret = clr_record_id(instance, record_id);
    }
    return ret;
}

static void record_low_power(void *instance, uint16_t id)
{
    nd_mbase_pd_active_flag_update(mbase_of(instance)) = 0x5A;
    recv_record_process(instance, id, NULL);
}

static __attribute__((noinline)) void low_power_start(void *instance, uint16_t id)
{
    set_activeflag(instance, id);
    record_low_power(instance, id);
}

static __attribute__((noinline)) int low_power_begin(uint8_t active)
{
    nd_event_duration_storage_t state = {{0, active}};
    return nd_event_duration_start(nd_event_duration_of(&state)) == ND_EVENT_STARTED;
}

static void power_off_low_power(void *instance)
{
    struct mbase_control_block_t *m = mbase_of(instance);
    uint16_t id = PowerOffS;
    uint8_t active = get_activeflag(instance, id);
    if (((stategrid_context_t *)instance)->ac_power_off_sec_cnt == 1 &&
        low_power_begin(active)) {
        low_power_start(instance, id);
        active = 1;
    }
    if (active) {
        nd_mbase_PowerOffS_time_low_power_cnt(m)++;
    }
}

static void power_abnormal_low_power(void *instance)
{
    struct mbase_control_block_t *m = mbase_of(instance);
    uint16_t id = PowerAbnormalS;
    if (get_activeflag(instance, id)) {
        nd_mbase_PowerAbnormalS_time_low_power_cnt(m)++;
    } else if ((nd_mbase_power_abnormal_tick(m) == 5) &&
               (nd_mbase_PowerAbnormalS_status(m) == ND_WIRE_STATUS_SET) &&
               low_power_begin(0)) {
        low_power_start(instance, id);
        nd_mbase_PowerAbnormalS_time_low_power_cnt(m)++;
    }
}

static void cover_open_low_power(void *instance)
{
    struct mbase_control_block_t *m = mbase_of(instance);
    uint16_t id = CoverOpenS;
    if (nd_mbase_pd_cover_EndRecord_flag(m) == 0x5A) {
        return;
    }
    nd_cover_open_rule_t rule = {.debounce_seconds = 2};
    union {
        nd_cover_open_state_storage_t storage;
        nd_cover_open_state_view_t view;
    } state;
    nd_cover_open_state_view_t *view = &state.view;
    *view = (nd_cover_open_state_view_t){
        .duration = nd_mbase_CoverOpenS_duration(m),
        .active = get_activeflag(instance, id),
        .accumulated_seconds = 0,
        .accumulated_low_power_seconds = nd_mbase_CoverOpenS_time_low_power_cnt(m),
    };
    nd_event_transition_t transition = nd_cover_open_step(
        nd_cover_open_state_of(&state.storage), &rule,
        (uint8_t)(nd_mbase_CoverOpenS_status(m) == ND_WIRE_STATUS_SET), 1);
    nd_mbase_CoverOpenS_duration(m) = view->duration;
    nd_mbase_CoverOpenS_time_low_power_cnt(m) = view->accumulated_low_power_seconds;
    if (transition == ND_EVENT_STARTED) {
        low_power_start(instance, id);
    } else if (transition == ND_EVENT_ENDED) {
        clr_activeflag(instance, id);
        nd_mbase_pd_cover_EndRecord_flag(m) = 0x5A;
        record_low_power(instance, (uint16_t)(id + 1));
    }
}

int event_LowPower_pro(void *instance, void *pipeline, void *mesg)
{
    (void)pipeline;
    (void)mesg;
    struct mbase_control_block_t *m = mbase_of(instance);
    void *port = res_port(instance);
    nd_mbase_pd_active_flag_update(m) = 0;
    power_off_low_power(instance);
    power_abnormal_low_power(instance);
    cover_open_low_power(instance);
    if (nd_mbase_pd_active_flag_update(m) == 0x5A) {
        uint32_t s_index = persistent_addr(nd_mbase_offset_active_flag());
        nd_set_offset_port(port, s_index, (uint8_t *)&(nd_mbase_active_flag(m))[0], 50);
    }
    return true;
}

int event_poweroff_save(void *instance, void *pipeline, void *mesg)
{
    (void)pipeline;
    (void)mesg;
    nd_mbase_pd_cover_EndRecord_flag(mbase_of(instance)) = 0;
    return 1;
}

typedef struct {
    uint8_t duration;
    uint8_t active;
    uint32_t accumulated_seconds;
    uint32_t accumulated_low_power_seconds;
} event_view_t;

typedef struct {
    uint16_t id;
    nd_event_transition_t (*step)(struct mbase_control_block_t *, event_view_t *);
} event_desc_t;

static nd_event_transition_t step_over_current(struct mbase_control_block_t *m, event_view_t *view)
{
    nd_over_current_rule_t rule = {
        .threshold = nd_mbase_OverCurrent_threshold(m) / 10,
        .debounce_seconds = nd_mbase_OverCurrent_duration_para(m),
    };
    return nd_over_current_step((nd_over_current_state_t *)(void *)view,
                                &rule, nd_mbase_current_l(m));
}

static nd_event_transition_t step_neutral_current(struct mbase_control_block_t *m, event_view_t *view)
{
    nd_neutral_current_rule_t rule = {
        .minimum_current = nd_mbase_ZeroLineErrS_Current_threshold(m) / 10,
        .rate_threshold = nd_mbase_ZeroLineErrS_rate_threshold(m),
        .debounce_seconds = nd_mbase_ZeroLineErrS_duration_para(m),
    };
    return nd_neutral_current_step((nd_neutral_current_state_t *)(void *)view,
                                   &rule, nd_mbase_current_l(m),
                                   nd_mbase_current_n(m));
}

static nd_event_transition_t step_power_off(struct mbase_control_block_t *m, event_view_t *view)
{
    uint32_t voltages[1] = {nd_mbase_voltage_ac(m)};
    nd_power_off_rule_t rule = {.debounce_seconds = 4};
    return nd_power_off_step((nd_power_off_state_t *)(void *)view,
                             &rule, voltages, 1, nd_mbase_volt_60(m), 0);
}

static nd_event_transition_t step_cover_open(struct mbase_control_block_t *m, event_view_t *view)
{
    nd_cover_open_rule_t rule = {.debounce_seconds = 2};
    return nd_cover_open_step(
        (nd_cover_open_state_t *)(void *)view, &rule,
        (uint8_t)(nd_mbase_CoverOpenS_status(m) == ND_WIRE_STATUS_SET), 0);
}

static nd_event_transition_t step_switch_err(struct mbase_control_block_t *m, event_view_t *view)
{
    nd_event_transition_t result = nd_switch_err_step(
        (nd_switch_err_state_t *)(void *)view, 3,
        nd_mbase_SwitchErrS_status(m),
        (uint8_t)(nd_mbase_relayerr_record(m) != 0x5A));
    if (result != ND_EVENT_NONE) {
        nd_mbase_relayerr_record(m) = 0;
    }
    return result;
}

static nd_event_transition_t step_emu_err(struct mbase_control_block_t *m, event_view_t *view)
{
    return nd_generic_event_step(
        (nd_generic_event_state_t *)(void *)view,
        nd_mbase_EmuErrS_duration_para(m),
        (uint8_t)(nd_mbase_EmuErrS_status(m) == ND_WIRE_STATUS_SET));
}

static nd_event_transition_t step_rtc_err(struct mbase_control_block_t *m, event_view_t *view)
{
    return nd_event_duration_step((nd_event_duration_t *)(void *)view, 0,
                                  nd_mbase_RTCErrS_status(m));
}

/* Slot order follows the contiguous duration and accumulated-time fields of
 * the persisted control block. */
#define EVENT_DUR_OFF nd_mbase_offset_OverCurrentAS_duration()
#define EVENT_ACC_OFF nd_mbase_offset_OverCurrentAS_acc_time()
#define EVENT_RTC_SLOT 6u

static const event_desc_t event_table[] = {
    {OverCurrentAS, step_over_current},
    {PowerOffS, step_power_off},
    {CoverOpenS, step_cover_open},
    {SwitchErrS, step_switch_err},
    {PowerAbnormalS, NULL},
    {EmuErrS, step_emu_err},
    {RTCErrS, step_rtc_err},
    {ZeroLineErrS, step_neutral_current},
};

void clr_event_duration(void *instance, uint16_t RecordId)
{
    uint8_t *m = (uint8_t *)mbase_of(instance);
    for (uint8_t i = 0; i < (uint8_t)(sizeof(event_table) / sizeof(event_table[0])); i++) {
        if (event_table[i].id == RecordId) {
            m[EVENT_DUR_OFF + i] = 0;
            return;
        }
    }
}

int event_pro(void *instance, void *pipeline, void *mesg)
{
    (void)mesg;
    struct mbase_control_block_t *m = mbase_of(instance);
    uint8_t *base = (uint8_t *)m;
    for (uint8_t i = 0; i < (uint8_t)(sizeof(event_table) / sizeof(event_table[0])); i++) {
        const event_desc_t *e = &event_table[i];
        if (e->step == NULL) {
            continue;
        }
        uint16_t id = e->id;
        event_view_t view;
        view.duration = base[EVENT_DUR_OFF + i];
        view.active = get_activeflag(instance, id);
        uint8_t acc_slot = (uint8_t)(i < EVENT_RTC_SLOT ? i : i - 1u);
        view.accumulated_seconds = (i == EVENT_RTC_SLOT)
            ? 0
            : *(uint32_t *)(base + EVENT_ACC_OFF + acc_slot * 4u);
        view.accumulated_low_power_seconds = 0;
        nd_event_transition_t r = e->step(m, &view);
        base[EVENT_DUR_OFF + i] = view.duration;
        if (i != EVENT_RTC_SLOT) {
            *(uint32_t *)(base + EVENT_ACC_OFF + acc_slot * 4u) = view.accumulated_seconds;
        }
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

static const uint16_t power_grid_close_ids[] = {
    OverCurrentAS, SwitchErrS, EmuErrS, ZeroLineErrS, PowerAbnormalS,
};

int event_PowerOn_pro(void *instance, void *pipeline, void *mesg)
{
    (void)pipeline;
    (void)mesg;
    struct mbase_control_block_t *m = mbase_of(instance);
    stategrid_context_t *ctx = (stategrid_context_t *)instance;
    uint32_t save_index;
    uint8_t payload[13];
    (void)nd_event_active_report_clear(instance);
    for (uint8_t i = 0; i < (uint8_t)(sizeof(power_grid_close_ids) / sizeof(power_grid_close_ids[0])); i++) {
        uint16_t id = power_grid_close_ids[i];
        if (nd_event_record_slot(instance, id, &save_index) < 0) {
            continue;
        }
        if (!get_activeflag(instance, id)) {
            continue;
        }
        const struct tm *when = (id == PowerAbnormalS)
                                    ? &ctx->time
                                    : &nd_mbase_powerdown_tm(m);
        if (nd_event_close_payload(instance, when, payload, sizeof(payload)) < 0) {
            continue;
        }
        clr_activeflag(instance, id);
        clr_event_duration(instance, id);
        recv_record_process(instance, (uint16_t)(id + 1), payload);
    }
    uint8_t *base = (uint8_t *)m;
    uint32_t *low = (uint32_t *)(base + nd_mbase_offset_PowerOffS_time_low_power_cnt());
    for (uint8_t i = 0; i < 3; i++) {
        uint32_t *acc = (uint32_t *)(base + EVENT_ACC_OFF +
                                     (i + 1u + (i >> 1)) * 4u);
        *acc += low[i];
        low[i] = 0;
    }
    return true;
}

int recv_record_process(void *instance, uint16_t record_id, uint8_t *payload)
{
    if (instance == NULL) {
        return 0;
    }
    stategrid_context_t *sg = instance;
    void *port = res_port(instance);
    uint8_t *data_buff = sg->work.work.record.data;
    uint32_t *capture = sg->work.work.record.captures;
    uint16_t remain_size = (uint16_t)STG_EVENT_RECORD_MAX;
    uint32_t save_index = 0;
    uint8_t mode = ND_RECORD_CAPTURE_START_MODE;
    memset(data_buff, 0, STG_EVENT_RECORD_MAX);
    if (nd_event_record_mode(instance, record_id, &mode) < 0) {
        return 0;
    }
    if (nd_event_record_slot(instance, record_id, &save_index) < 0) {
        return -1;
    }
    (void)nd_event_capture_list(instance, record_id, capture,
                                (uint8_t)STG_EVENT_CAPTURE_SLOTS);
    uint8_t *p = data_buff;
    if (mode == ND_RECORD_CAPTURE_END_MODE) {
        struct circular_info_t circular_info;
        circular_info.mode = 0;
        circular_info.curr_num = 0;
        circular_info.valid_num = 0;
        if (nd_log_output_port(port, save_index, p, 1, &circular_info) < 0 ||
            circular_info.valid_num == 0) {
            return -1;
        }
        circular_info.curr_num = circular_info.valid_num - 1;
        if (nd_log_output_port(port, save_index, p, circular_info.unit_size,
                               &circular_info) < 0) {
            return -1;
        }
    }
    for (uint8_t i = 0; i < capture[0]; i++) {
        int ret = nd_event_capture_value(instance, record_id, capture[1 + i],
                                         mode, payload, p, remain_size);
        if (ret < 0) {
            return -1;
        }
        p += ret;
        remain_size -= (uint16_t)ret;
    }
    uint16_t captured = (uint16_t)(p - data_buff);
    if (mode == ND_RECORD_CAPTURE_END_MODE) {
        nd_log_append_revise_port(port, save_index, data_buff, 0, captured);
    } else {
        (void)nd_event_sequence_next(instance, record_id, (data_buff + 1));
        nd_log_append_port(port, save_index, data_buff, captured);
    }
    if ((uint8_t)(mode - ND_RECORD_CAPTURE_START_MODE) <= 1u &&
        (record_id != MeterWrR) && (record_id != MeterWr645S) &&
        (record_id != MeterWr645R)) {
        (void)nd_event_report_commit_post(instance, record_id);
    }
    if (BillFreeze == record_id) {
        struct mbase_control_block_t *m = mbase_of(instance);
        if (nd_mbase_first_MbillDay_flag(m) == 0x5A) {
            if (metering_energy_clear_month(
                    metering_energy_ledger_from_instance(instance)) == 0) {
                Save_EC2(instance, 1);
            }
            nd_mbase_first_MbillDay_flag(m) = 0;
        }
    }
    clr_recordflag(instance, record_id);
    return 1;
}

int sync_data_event(void *instance, uint16_t record_id)
{
    recv_record_process(instance, record_id, (uint8_t *)init_zero_pool);
    return 0;
}

static int program_list_add(void *instance, void *task, void *mesg,
                            const program_list_t *list, uint32_t oad,
                            uint8_t tag)
{
    struct mbase_control_block_t *m = mbase_of(instance);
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
    }
    record_event_no_mesg_pro(instance, task, list->record_id, NULL,
                             first ? 1 : -1);
    return ret < 0 ? ret : 1;
}

int MeterWr_obj_list_clear(void *instance, void *task, void *mesg)
{
    (void)task;
    (void)mesg;
    return program_list_clear(instance, &program_lists[0]);
}

int MeterWr_obj_list_add(void *instance, void *task, void *mesg, uint32_t oad,
                         uint8_t tag)
{
    return program_list_add(instance, task, mesg, &program_lists[0], oad, tag);
}

int MeterWr645_obj_list_clear(void *instance, void *task, void *mesg)
{
    (void)task;
    (void)mesg;
    return program_list_clear(instance, &program_lists[1]);
}

int MeterWr645_obj_list_add(void *instance, void *task, void *mesg,
                            uint32_t oad, uint8_t tag)
{
    return program_list_add(instance, task, mesg, &program_lists[1], oad, tag);
}

int trigger_MeterWr645_record(void *instance, uint32_t DI645, uint8_t tag)
{
    struct mbase_control_block_t *m = mbase_of(instance);
    if (nd_mbase_factor_mode(m) || (DI645 == 0xA8000100)) {
        return 1;
    }
    MeterWr645_obj_list_add(instance, NULL, NULL, DI645, tag);
    if (nd_mbase_metertype(m) & F_Password_En) {
        MeterWr645_obj_list_clear(instance, NULL, NULL);
    }
    return 0;
}

static __attribute__((noinline)) void tm_to_datetime(const struct tm *t, nd_datetime_t *d)
{
    d->second = (uint8_t)t->tm_sec;
    d->minute = (uint8_t)t->tm_min;
    d->hour = (uint8_t)t->tm_hour;
    d->day = (uint8_t)t->tm_mday;
    d->month = (uint8_t)(t->tm_mon + 1);
    d->year = (uint16_t)(t->tm_year + 1900);
}

static void datetime_to_tm(const nd_datetime_t *d, struct tm *t)
{
    t->tm_sec = d->second;
    t->tm_min = d->minute;
    t->tm_hour = d->hour;
    t->tm_mday = d->day;
    t->tm_mon = (int)(d->month - 1);
    t->tm_year = (int)(d->year - 1900);
}

static void mac_run(void *instance, int add)
{
    stategrid_context_t *ctx = instance;
    struct mbase_control_block_t *m = mbase_of(instance);
    nd_mac_suspend_state_view_t *view =
        (nd_mac_suspend_state_view_t *)&ctx->mac_suspend;
    nd_mac_suspend_state_t *state = nd_mac_suspend_state_of(&ctx->mac_suspend);
    nd_datetime_t now;
    tm_to_datetime(&ctx->time, &now);
    *view = (nd_mac_suspend_state_view_t){
        .error_count = nd_mbase_mac_err_cnt(m),
        .suspended = nd_mbase_mac_suspend_state(m),
        .suspend_date_set = (uint8_t)(nd_mbase_mac_suspend_date(m)[0] != 0),
        .suspend_day = nd_mbase_mac_suspend_date(m)[0],
        .suspend_month = nd_mbase_mac_suspend_date(m)[1],
        .suspend_year = (uint16_t)(nd_mbase_mac_suspend_date(m)[2] + 1900),
    };
    if (add) {
        nd_mac_suspend_add(state, 200, &now);
    } else if (nd_mac_suspend_step(state, 200, &now)) {
        nd_mbase_password_err_cnt(m) = 0;
    }
    nd_mbase_mac_err_cnt(m) = (uint8_t)view->error_count;
    nd_mbase_mac_suspend_state(m) = view->suspended;
    if (view->suspend_date_set) {
        nd_mbase_mac_suspend_date(m)[0] = view->suspend_day;
        nd_mbase_mac_suspend_date(m)[1] = view->suspend_month;
        nd_mbase_mac_suspend_date(m)[2] = (uint8_t)(view->suspend_year - 1900);
    }
}

void mac_err_cnt_add(void *instance)
{
    mac_run(instance, 1);
}

void mac_suspend_reset(void *instance)
{
    struct mbase_control_block_t *m = mbase_of(instance);
    nd_mac_suspend_state_t *state =
        nd_mac_suspend_state_of(&((stategrid_context_t *)instance)->mac_suspend);
    nd_mbase_mac_suspend_state(m) = false;
    memset(nd_mbase_mac_suspend_date(m), 0, 3);
    nd_mbase_mac_err_cnt(m) = 0;
    memset(state, 0, sizeof(nd_mac_suspend_state_view_t));
}

void mac_suspend_sec_pro(void *instance, void *task)
{
    (void)task;
    mac_run(instance, 0);
}

static void set_default_rtc(struct tm *t)
{
    nd_datetime_t value;
    nd_rtc_default_datetime(&value);
    datetime_to_tm(&value, t);
}

static void tm_to_mcu_rtc_bcd(struct tm t, uint8_t *des)
{
    nd_datetime_t value;
    tm_to_datetime(&t, &value);
    nd_calendar_to_rtc_bcd(&value, des);
    des[6] = nd_calendar_weekday(value.day, value.month, value.year);
}

int save_RtcBat_work_time(void *instance)
{
    struct mbase_control_block_t *m = mbase_of(instance);
    uint32_t batTime = 0;
    (void)param_get(instance, Bat_UseTime, &batTime, 4);
    batTime += nd_mbase_battery_used_time_cnt(m);
    (void)param_set(instance, Bat_UseTime, &batTime, 4);
    nd_mbase_battery_used_time_cnt(m) = 0;
    return 0;
}

static void set_time_marker(void *instance, uint32_t id, const struct tm *time)
{
    uint8_t buffer[7], temp[7];
    rtc_format_change_from_tm((struct tm *)time, temp);
    mem_swap_cpy(&buffer[0], &temp[0], 7);
    (void)param_set(instance, id, buffer, 7);
}

int rtc_check_poweron(void *instance)
{
    struct mbase_control_block_t *m = mbase_of(instance);
    struct tm *now = &((stategrid_context_t *)instance)->time;
    uint8_t settimebuf[7];
    struct tm temp_tm = nd_mbase_powerdown_tm(m);
    if (false == rtc_tm_valid(&temp_tm)) {
        set_default_rtc(&temp_tm);
    }
    if (!nd_rtc_poweron_fault((uint8_t)(rtc_tm_valid(now) ? 1 : 0),
                              rtc_mktime(now), rtc_mktime(&temp_tm))) {
        return 1;
    }
    record_rollback_after_set_time(instance, 0x5A);
    set_time_marker(instance, BeforSetT_Time, now);
    set_time_marker(instance, AfterSetT_Time, &temp_tm);
    record_rollback_after_set_time(instance, 0);
    tm_to_mcu_rtc_bcd(temp_tm, settimebuf);
    write_mcu_rtc(0, settimebuf, 7);
    read_mcu_rtc(0x00, now);
    nd_mbase_RTCErrS_status(m) = 1;
    clr_last_bill_time(instance, LastBillingTime);
    clr_last_bill_time(instance, LastDayFreezTime);
    return -1;
}

void write_powerdown_time(void *instance)
{
    struct mbase_control_block_t *m = mbase_of(instance);
    uint32_t addr = persistent_addr(nd_mbase_offset_powerdown_tm());
    nd_mbase_powerdown_tm(m) = ((stategrid_context_t *)instance)->time;
    nd_set_offset_port(res_port(instance), addr,
                       (uint8_t *)&nd_mbase_powerdown_tm(m),
                       sizeof(struct tm));
}

void updata_powerdown_time(void *instance)
{
    nd_datetime_t now;
    tm_to_datetime(&((stategrid_context_t *)instance)->time, &now);
    if (nd_rtc_snapshot_due(&now)) {
        write_powerdown_time(instance);
    }
}
