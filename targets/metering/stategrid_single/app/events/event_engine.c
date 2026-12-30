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

#define MBASE_OF(instance) (((stategrid_context_t *)(instance))->mbase)
#define PERSISTENT_OFF(offset) \
    ((uint16_t)((uint32_t)(offset) - nd_mbase_offset_persistent_section_start()))

uint32_t sg_event_seq_read(void *instance, uint32_t sequence_index);
void sg_event_seq_write(void *instance, uint32_t sequence_index, uint32_t sequence,
                        int persist_minute);
void sg_tm_to_datetime(const struct tm *t, nd_datetime_t *d);
void sg_datetime_to_tm(const nd_datetime_t *in, struct tm *out);

__attribute__((noinline))
uint32_t sg_event_seq_read(void *instance, uint32_t sequence_index)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    uint16_t seq = (uint16_t)sequence_index;
    uint32_t slot = (uint32_t)(seq - MinuteFreeze1_seq);
    if (slot <= 7u) {
        return nd_mbase_minute_freeze_seq(m)[slot];
    }
    uint32_t sequence = 0;
    (void)sg_param_read(instance, seq, (uint8_t *)&sequence, sizeof(sequence));
    return sequence;
}

__attribute__((noinline))
void sg_event_seq_write(void *instance, uint32_t sequence_index, uint32_t sequence,
                        int persist_minute)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    uint16_t seq = (uint16_t)sequence_index;
    uint32_t slot = (uint32_t)(seq - MinuteFreeze1_seq);
    if (slot <= 7u) {
        uint32_t *seq_ptr = &nd_mbase_minute_freeze_seq(m)[slot];
        *seq_ptr = sequence;
        if (persist_minute) {
            sg_ee_region_io(instance, SG_EE_PERSIST,
                            PERSISTENT_OFF(nd_mbase_offset_minute_freeze_seq() +
                                           slot * 4u),
                            (uint8_t *)seq_ptr, 4, 1);
        }
    } else {
        (void)sg_param_write(instance, seq, &sequence, sizeof(sequence));
    }
}

__attribute__((noinline))
void sg_tm_to_datetime(const struct tm *t, nd_datetime_t *d)
{
    d->second = (uint8_t)t->tm_sec;
    d->minute = (uint8_t)t->tm_min;
    d->hour = (uint8_t)t->tm_hour;
    d->day = (uint8_t)t->tm_mday;
    d->month = (uint8_t)(t->tm_mon + 1);
    d->year = (uint16_t)(t->tm_year + 1900);
}

__attribute__((noinline))
void sg_datetime_to_tm(const nd_datetime_t *in, struct tm *out)
{
    out->tm_sec = in->second;
    out->tm_min = in->minute;
    out->tm_hour = in->hour;
    out->tm_mday = in->day;
    out->tm_mon = in->month - 1;
    out->tm_year = in->year - 1900;
}

static int param_read(void *instance, uint32_t id, void *buf, uint16_t len)
{
    return sg_param_read(instance, (uint16_t)id, buf, len);
}

static int param_write(void *instance, uint32_t id, const void *buf, uint16_t len)
{
    return sg_param_write(instance, (uint16_t)id, buf, len);
}

static __attribute__((noinline)) uint8_t *flag_byte(void *instance, uint16_t id, int record)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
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
    return param_write(instance, list->list_id, tempbuf, sizeof(tempbuf));
}

static int clr_record_id(void *instance, uint16_t record_id)
{
    void *port = instance;
    nd_event_clear_info_t info;
    if (instance == NULL || nd_event_clear_info(instance, record_id, &info) < 0) {
        return -1;
    }
    struct mbase_control_block_t *m = MBASE_OF(instance);
    nd_log_clean_port(port, info.save_index);
    sg_event_seq_write(instance, info.sequence_index, 0, 1);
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
        (void)param_write(instance, LastBroadcastTimeERR, init_zero_pool, 3);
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

static __attribute__((noinline)) int clear_ids(void *instance, const uint8_t *ids, uint16_t num,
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

static const uint8_t freeze_clear_ids[] = {
    MinuteFreeze1, MinuteFreeze2, MinuteFreeze3, MinuteFreeze4,
    MinuteFreeze5, MinuteFreeze6, MinuteFreeze7, MinuteFreeze8,
    HourFreeze, DayFreeze, BillFreeze, MonthFreeze, SeasonTabCutFreeze,
    DayTabCutFreeze, StepCutFreeze, InstantFreeze,
};
static const uint8_t event_clear_ids[] = {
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

static void clr_bill_times(void *instance)
{
    (void)clr_last_bill_time(instance, LastBillingTime);
    (void)clr_last_bill_time(instance, LastDayFreezTime);
}

int meter_clr(void *instance)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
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
    clr_bill_times(instance);
    if (nd_mbase_factor_mode(m) == true) {
        clr_record_id(instance, MeterClrS);
        (void)param_write(instance, Bat_UseTime, init_zero_pool, 4);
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
    return param_write(instance, ID, init_zero_pool, 6);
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
        for (uint8_t i = scheme; i < 8; i++) {
            ret = clr_record_id(instance,
                                (uint16_t)(MinuteFreeze1 + i));
        }
    } else {
        ret = clr_record_id(instance, record_id);
    }
    return ret;
}

static void record_low_power(void *instance, uint16_t id)
{
    nd_mbase_pd_active_flag_update(MBASE_OF(instance)) = 0x5A;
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
    return nd_event_duration_start(
               (nd_event_duration_t *)(void *)&state) == ND_EVENT_STARTED;
}

static __attribute__((noinline)) nd_event_transition_t cover_open_step(
    void *instance, nd_cover_open_state_view_t *view, uint8_t low_power)
{
    nd_cover_open_rule_t rule = {.debounce_seconds = 2};
    return nd_cover_open_step((nd_cover_open_state_t *)(void *)view, &rule,
                              (uint8_t)(nd_mbase_CoverOpenS_status(MBASE_OF(instance))
                                        == ND_WIRE_STATUS_SET),
                              low_power);
}

int event_LowPower_pro(void *instance, void *pipeline, void *mesg)
{
    (void)pipeline;
    (void)mesg;
    struct mbase_control_block_t *m = MBASE_OF(instance);
    uint8_t *pd = (uint8_t *)m + nd_mbase_offset_pd_cover_EndRecord_flag();
    uint32_t *low = (uint32_t *)((uint8_t *)m +
                                 nd_mbase_offset_PowerOffS_time_low_power_cnt());
    pd[1] = 0;

    uint16_t id = PowerOffS;
    uint8_t active = get_activeflag(instance, id);
    if (((stategrid_context_t *)instance)->ac_power_off_sec_cnt == 1 &&
        low_power_begin(active)) {
        low_power_start(instance, id);
        active = 1;
    }
    if (active) {
        low[0]++;
    }

    id = PowerAbnormalS;
    if (get_activeflag(instance, id)) {
        low[2]++;
    } else if ((nd_mbase_power_abnormal_tick(m) == 5) &&
               (nd_mbase_PowerAbnormalS_status(m) == ND_WIRE_STATUS_SET) &&
               low_power_begin(0)) {
        low_power_start(instance, id);
        low[2]++;
    }

    id = CoverOpenS;
    if (pd[0] != 0x5A) {
        nd_cover_open_state_view_t view = {
            .duration = nd_mbase_CoverOpenS_duration(m),
            .active = get_activeflag(instance, id),
            .accumulated_seconds = 0,
            .accumulated_low_power_seconds = low[1],
        };
        nd_event_transition_t transition = cover_open_step(instance, &view, 1);
        nd_mbase_CoverOpenS_duration(m) = view.duration;
        low[1] = view.accumulated_low_power_seconds;
        if (transition == ND_EVENT_STARTED) {
            low_power_start(instance, id);
        } else if (transition == ND_EVENT_ENDED) {
            clr_activeflag(instance, id);
            pd[0] = 0x5A;
            record_low_power(instance, (uint16_t)(id + 1));
        }
    }
    if (pd[1] == 0x5A) {
        sg_ee_region_io(instance, SG_EE_PERSIST,
                        PERSISTENT_OFF(nd_mbase_offset_active_flag()),
                        (uint8_t *)&(nd_mbase_active_flag(m))[0], 50, 1);
    }
    return true;
}

int event_poweroff_save(void *instance, void *pipeline, void *mesg)
{
    (void)pipeline;
    (void)mesg;
    nd_mbase_pd_cover_EndRecord_flag(MBASE_OF(instance)) = 0;
    return 1;
}

typedef struct {
    uint8_t duration;
    uint8_t active;
    uint32_t accumulated_seconds;
    uint32_t accumulated_low_power_seconds;
} event_view_t;

/* Slot order follows the contiguous duration and accumulated-time fields of
 * the persisted control block. */
#define EVENT_DUR_OFF nd_mbase_offset_OverCurrentAS_duration()
#define EVENT_ACC_OFF nd_mbase_offset_OverCurrentAS_acc_time()
#define EVENT_RTC_SLOT 6u
#define EVENT_SKIP_SLOT 4u

static const uint8_t event_ids[] = {
    OverCurrentAS, PowerOffS, CoverOpenS, SwitchErrS, PowerAbnormalS,
    EmuErrS, RTCErrS, ZeroLineErrS,
};

void clr_event_duration(void *instance, uint16_t RecordId)
{
    uint8_t *m = (uint8_t *)MBASE_OF(instance);
    for (uint8_t i = 0; i < (uint8_t)(sizeof(event_ids) / sizeof(event_ids[0])); i++) {
        if (event_ids[i] == RecordId) {
            m[EVENT_DUR_OFF + i] = 0;
            return;
        }
    }
}

int event_pro(void *instance, void *pipeline, void *mesg)
{
    (void)mesg;
    struct mbase_control_block_t *m = MBASE_OF(instance);
    uint8_t *base = (uint8_t *)m;
    for (uint8_t i = 0; i < (uint8_t)(sizeof(event_ids) / sizeof(event_ids[0])); i++) {
        if (i == EVENT_SKIP_SLOT) {
            continue;
        }
        uint16_t id = event_ids[i];
        event_view_t view;
        uint32_t *acc = NULL;
        view.duration = base[EVENT_DUR_OFF + i];
        view.active = get_activeflag(instance, id);
        if (i == EVENT_RTC_SLOT) {
            view.accumulated_seconds = 0;
        } else {
            uint8_t acc_slot = (uint8_t)(i < EVENT_RTC_SLOT ? i : i - 1u);
            acc = (uint32_t *)(base + EVENT_ACC_OFF + acc_slot * 4u);
            view.accumulated_seconds = *acc;
        }
        view.accumulated_low_power_seconds = 0;
        nd_event_transition_t r;
        switch (i) {
        case 0: {
            nd_over_current_rule_t rule = {
                .threshold = nd_mbase_OverCurrent_threshold(m) / 10,
                .debounce_seconds = nd_mbase_OverCurrent_duration_para(m),
            };
            r = nd_over_current_step((nd_over_current_state_t *)(void *)&view,
                                     &rule, nd_mbase_current_l(m));
            break;
        }
        case 1: {
            uint32_t voltages[1] = {nd_mbase_voltage_ac(m)};
            nd_power_off_rule_t rule = {.debounce_seconds = 4};
            r = nd_power_off_step((nd_power_off_state_t *)(void *)&view,
                                  &rule, voltages, 1, nd_mbase_volt_60(m), 0);
            break;
        }
        case 2:
            r = cover_open_step(
                instance, (nd_cover_open_state_view_t *)(void *)&view, 0);
            break;
        case 3:
            r = nd_switch_err_step(
                (nd_switch_err_state_t *)(void *)&view, 3,
                nd_mbase_SwitchErrS_status(m),
                (uint8_t)(nd_mbase_relayerr_record(m) != 0x5A));
            if (r != ND_EVENT_NONE) {
                nd_mbase_relayerr_record(m) = 0;
            }
            break;
        case 5:
            r = nd_generic_event_step(
                (nd_generic_event_state_t *)(void *)&view,
                nd_mbase_EmuErrS_duration_para(m),
                (uint8_t)(nd_mbase_EmuErrS_status(m) == ND_WIRE_STATUS_SET));
            break;
        case 6:
            r = nd_event_duration_step((nd_event_duration_t *)(void *)&view, 0,
                                       nd_mbase_RTCErrS_status(m));
            break;
        case 7: {
            nd_neutral_current_rule_t rule = {
                .minimum_current = nd_mbase_ZeroLineErrS_Current_threshold(m) / 10,
                .rate_threshold = nd_mbase_ZeroLineErrS_rate_threshold(m),
                .debounce_seconds = nd_mbase_ZeroLineErrS_duration_para(m),
            };
            r = nd_neutral_current_step((nd_neutral_current_state_t *)(void *)&view,
                                        &rule, nd_mbase_current_l(m),
                                        nd_mbase_current_n(m));
            break;
        }
        default:
            r = ND_EVENT_NONE;
            break;
        }
        base[EVENT_DUR_OFF + i] = view.duration;
        if (acc != NULL) {
            *acc = view.accumulated_seconds;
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

static const uint8_t power_grid_close_ids[] = {
    OverCurrentAS, SwitchErrS, EmuErrS, ZeroLineErrS, PowerAbnormalS,
};

int event_PowerOn_pro(void *instance, void *pipeline, void *mesg)
{
    (void)pipeline;
    (void)mesg;
    struct mbase_control_block_t *m = MBASE_OF(instance);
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
    uint32_t *acc = (uint32_t *)(base + EVENT_ACC_OFF);
    for (uint8_t i = 0; i < 3; i++) {
        acc[i == 2 ? 4 : i + 1] += low[i];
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
    uint8_t *data_buff = sg->work.work.record.data;
    uint32_t *capture = sg->work.work.record.captures;
    uint16_t remain_size = (uint16_t)STG_EVENT_RECORD_MAX;
    nd_event_catalog_entry_t entry;
    struct record_storage_id_info_t info;
    memset(data_buff, 0, STG_EVENT_RECORD_MAX);
    if (!nd_event_catalog_lookup(record_id, &entry)) {
        return 0;
    }
    uint8_t mode = entry.mode;
    if (get_record_id_info(instance, entry.oad, &info) <= 0) {
        return -1;
    }
    uint32_t save_index = info.save_index;
    capture[0] = 0;
    (void)get_capture_list(instance, entry.oad, capture, 3);
    if (capture[0] > (uint32_t)(STG_EVENT_CAPTURE_SLOTS - 1u)) {
        capture[0] = STG_EVENT_CAPTURE_SLOTS - 1u;
    }
    uint8_t *p = data_buff;
    if (mode == ND_RECORD_CAPTURE_END_MODE) {
        struct circular_info_t circular_info;
        circular_info.mode = 0;
        circular_info.curr_num = 0;
        circular_info.valid_num = 0;
        if (nd_log_output_port(instance, save_index, p, 1, &circular_info) < 0 ||
            circular_info.valid_num == 0) {
            return -1;
        }
        circular_info.curr_num = circular_info.valid_num - 1;
        if (nd_log_output_port(instance, save_index, p, circular_info.unit_size,
                               &circular_info) < 0) {
            return -1;
        }
    }
    uint8_t capture_count = (uint8_t)capture[0];
    for (uint8_t i = 0; i < capture_count; i++) {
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
        nd_log_append_revise_port(instance, save_index, data_buff, 0, captured);
    } else {
        uint32_t sequence = sg_event_seq_read(instance, info.sequence_index);
        mem_swap_cpy(data_buff + 1, (uint8_t *)&sequence, 4);
        sg_event_seq_write(instance, info.sequence_index, sequence + 1u, 0);
        nd_log_append_port(instance, save_index, data_buff, captured);
    }
    if ((uint8_t)(mode - ND_RECORD_CAPTURE_START_MODE) <= 1u &&
        (record_id != MeterWrR) && (record_id != MeterWr645S) &&
        (record_id != MeterWr645R)) {
        (void)nd_event_report_commit_post(instance, record_id);
    }
    if (BillFreeze == record_id) {
        struct mbase_control_block_t *m = MBASE_OF(instance);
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
    struct mbase_control_block_t *m = MBASE_OF(instance);
    uint8_t tempbuf[52];
    memset(tempbuf, 0, sizeof(tempbuf));
    if (param_read(instance, list->list_id, tempbuf, sizeof(tempbuf)) < 0) {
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
    int ret = param_write(instance, list->list_id, tempbuf, sizeof(tempbuf));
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
    struct mbase_control_block_t *m = MBASE_OF(instance);
    if (nd_mbase_factor_mode(m) || (DI645 == 0xA8000100)) {
        return 1;
    }
    MeterWr645_obj_list_add(instance, NULL, NULL, DI645, tag);
    if (nd_mbase_metertype(m) & F_Password_En) {
        MeterWr645_obj_list_clear(instance, NULL, NULL);
    }
    return 0;
}

static void mac_run(void *instance, int add)
{
    stategrid_context_t *ctx = instance;
    struct mbase_control_block_t *m = MBASE_OF(instance);
    nd_mac_suspend_state_view_t *view =
        (nd_mac_suspend_state_view_t *)&ctx->mac_suspend;
    nd_mac_suspend_state_t *state =
        (nd_mac_suspend_state_t *)(void *)&ctx->mac_suspend;
    nd_datetime_t now;
    sg_tm_to_datetime(&ctx->time, &now);
    uint8_t *mac = (uint8_t *)m + nd_mbase_offset_mac_err_cnt();
    *view = (nd_mac_suspend_state_view_t){
        .error_count = mac[0],
        .suspended = nd_mbase_mac_suspend_state(m),
        .suspend_date_set = (uint8_t)(mac[1] != 0),
        .suspend_day = mac[1],
        .suspend_month = mac[2],
        .suspend_year = (uint16_t)(mac[3] + 1900),
    };
    if (add) {
        nd_mac_suspend_add(state, 200, &now);
    } else if (nd_mac_suspend_step(state, 200, &now)) {
        mac[4] = 0;
    }
    mac[0] = (uint8_t)view->error_count;
    nd_mbase_mac_suspend_state(m) = view->suspended;
    if (view->suspend_date_set) {
        mac[1] = view->suspend_day;
        mac[2] = view->suspend_month;
        mac[3] = (uint8_t)(view->suspend_year - 1900);
    }
}

void mac_err_cnt_add(void *instance)
{
    mac_run(instance, 1);
}

void mac_suspend_reset(void *instance)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    nd_mac_suspend_state_t *state =
        (nd_mac_suspend_state_t *)(void *)&((stategrid_context_t *)instance)->mac_suspend;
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

int save_RtcBat_work_time(void *instance)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    uint32_t batTime = 0;
    (void)param_read(instance, Bat_UseTime, &batTime, 4);
    batTime += nd_mbase_battery_used_time_cnt(m);
    (void)param_write(instance, Bat_UseTime, &batTime, 4);
    nd_mbase_battery_used_time_cnt(m) = 0;
    return 0;
}

static void set_time_marker(void *instance, uint32_t id, const struct tm *time)
{
    uint8_t buffer[7];
    rtc_format_change_from_tm((struct tm *)time, buffer);
    swap_buffer(buffer, 7);
    (void)param_write(instance, id, buffer, 7);
}

int rtc_check_poweron(void *instance)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    struct tm *now = &((stategrid_context_t *)instance)->time;
    uint8_t settimebuf[7];
    struct tm temp_tm = nd_mbase_powerdown_tm(m);
    if (!rtc_tm_valid(&temp_tm)) {
        nd_datetime_t value;
        nd_rtc_default_datetime(&value);
        sg_datetime_to_tm(&value, &temp_tm);
    }
    if (!nd_rtc_poweron_fault((uint8_t)rtc_tm_valid(now),
                              rtc_mktime(now), rtc_mktime(&temp_tm))) {
        return 1;
    }
    record_rollback_after_set_time(instance, 0x5A);
    set_time_marker(instance, BeforSetT_Time, now);
    set_time_marker(instance, AfterSetT_Time, &temp_tm);
    record_rollback_after_set_time(instance, 0);
    nd_datetime_t value;
    sg_tm_to_datetime(&temp_tm, &value);
    nd_calendar_to_rtc_bcd(&value, settimebuf);
    settimebuf[6] = nd_calendar_weekday(value.day, value.month, value.year);
    write_mcu_rtc(0, settimebuf, 7);
    read_mcu_rtc(0x00, now);
    nd_mbase_RTCErrS_status(m) = 1;
    clr_bill_times(instance);
    return -1;
}

void write_powerdown_time(void *instance)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    nd_mbase_powerdown_tm(m) = ((stategrid_context_t *)instance)->time;
    sg_ee_region_io(instance, SG_EE_PERSIST,
                    PERSISTENT_OFF(nd_mbase_offset_powerdown_tm()),
                    (uint8_t *)&nd_mbase_powerdown_tm(m),
                    sizeof(struct tm), 1);
}

void updata_powerdown_time(void *instance)
{
    nd_datetime_t now;
    sg_tm_to_datetime(&((stategrid_context_t *)instance)->time, &now);
    if (nd_rtc_snapshot_due(&now)) {
        write_powerdown_time(instance);
    }
}

void nd_record_message_send(void *instance, uint16_t record_id)
{
    stategrid_record_enqueue((stategrid_context_t *)instance, record_id);
}
