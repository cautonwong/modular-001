/* Unified State Grid event & freeze record engine:
 *   - shared flag, sequence, circular log peek/commit, datetime helpers
 *   - event data port (nd_event_*, sg_event_seq_*)
 *   - unified record capture & commit (recv_record_process)
 *   - table-driven event judges (event_pro, event_LowPower_pro, event_PowerOn_pro)
 *   - clear/reset, programming list, MAC suspension, RTC power-on check
 *   - periodic/bill/instant/backfill/rollback/sector-sizing freeze engine
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "components/core/ports/platform.h"
#include "components/core/ports/record_storage.h"
#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/app_config.h"
#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"
#include "components/profiles/stategrid_single/include/dl698_report_port.h"
#include "components/profiles/stategrid_single/include/event_data_port.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "components/profiles/stategrid_single/include/freeze_applications.h"
#include "components/profiles/stategrid_single/include/freeze_data_port.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/message.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "components/profiles/stategrid_single/include/nd_sg645_record.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/object/nd_obj_record.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/profiles/stategrid_single/protocol698/factory_cfg.h"
#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_object_port.h"
#include "components/storage/engine/freeze_layout.h"
#include "domains/common/calendar.h"
#include "domains/telemetry/events/duration.h"
#include "domains/telemetry/events/event_id.h"
#include "domains/telemetry/events/program_list.h"
#include "domains/telemetry/events/record_capture.h"
#include "domains/telemetry/events/record_message.h"
#include "domains/telemetry/events/rtc.h"
#include "domains/telemetry/freeze/backfill.h"
#include "lib_ana.h"
#include "targets/metering/stategrid_single/app/app_entry.h"
#include "targets/metering/stategrid_single/app/events/events_applications.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "targets/metering/stategrid_single/app/metering_energy_adapter.h"
#include "targets/metering/stategrid_single/app/param_access.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_record_port.h"
#include "targets/metering/stategrid_single/app/sg_adapters.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/protocol698/event_oad_view.h"
#include "targets/metering/stategrid_single/protocol698/record_capture_view.h"

#define MBASE_OF(instance) (((stategrid_context_t *)(instance))->mbase)

#define EVENT_DUR_OFF nd_mbase_offset_OverCurrentAS_duration()
#define EVENT_ACC_OFF nd_mbase_offset_OverCurrentAS_acc_time()
#define EVENT_STS_OFF nd_mbase_offset_CoverOpenS_status()
#define EVENT_DPARA_OFF nd_mbase_offset_OverCurrent_duration_para()

_Static_assert(nd_mbase_offset_SwitchErrS_status() == nd_mbase_offset_CoverOpenS_status() + 1u
                   && nd_mbase_offset_EmuErrS_status() == nd_mbase_offset_CoverOpenS_status() + 4u
                   && nd_mbase_offset_RTCErrS_status() == nd_mbase_offset_CoverOpenS_status() + 5u,
               "event status fields must remain contiguous");
_Static_assert(nd_mbase_offset_EmuErrS_duration_para() == nd_mbase_offset_OverCurrent_duration_para() + 4u
                   && nd_mbase_offset_ZeroLineErrS_duration_para() == nd_mbase_offset_OverCurrent_duration_para() + 6u,
               "event duration parameter fields must remain contiguous");
_Static_assert(nd_mbase_offset_mac_suspend_date() == nd_mbase_offset_mac_err_cnt() + 1u
                   && nd_mbase_offset_password_err_cnt() == nd_mbase_offset_mac_err_cnt() + 4u,
               "mac suspend fields must remain contiguous");

/* -------------------------------------------------------------------------
 * Shared datetime, flag, sequence & circular-log helpers
 * ------------------------------------------------------------------------- */

static __attribute__((noinline)) void sg_tm_to_dt(const struct tm *t,
                                                  nd_datetime_t *d)
{
    d->second = (uint8_t)t->tm_sec;
    d->minute = (uint8_t)t->tm_min;
    d->hour = (uint8_t)t->tm_hour;
    d->day = (uint8_t)t->tm_mday;
    d->month = (uint8_t)(t->tm_mon + 1);
    d->year = (uint16_t)(t->tm_year + 1900);
}

static __attribute__((noinline)) void sg_dt_to_tm(const nd_datetime_t *in,
                                                  struct tm *out)
{
    out->tm_sec = in->second;
    out->tm_min = in->minute;
    out->tm_hour = in->hour;
    out->tm_mday = in->day;
    out->tm_mon = in->month - 1;
    out->tm_year = in->year - 1900;
}

static __attribute__((noinline)) uint32_t sg_dt_key(const nd_datetime_t *d)
{
    uint32_t k = ((((uint32_t)d->year << 4) + d->month) << 5) + d->day;
    return (((k << 5) + d->hour) << 1)
           | (uint32_t)((d->minute | d->second) != 0u);
}

static __attribute__((noinline)) void sg_read_dt(void *instance, uint16_t id,
                                                 nd_datetime_t *out)
{
    uint8_t p[6];

    (void)sg_param_read(instance, id, p, sizeof(p));
    out->second = p[0];
    out->minute = p[1];
    out->hour = p[2];
    out->day = p[3];
    out->month = (uint8_t)(p[4] ? p[4] : 1u);
    out->year = (uint16_t)(p[5] + 2000u);
}

static void sg_write_dt(void *instance, uint16_t id, const nd_datetime_t *dt)
{
    uint8_t p[6] = {
        dt->second, dt->minute, dt->hour, dt->day, dt->month,
        (uint8_t)(dt->year - 2000u),
    };
    (void)sg_param_write(instance, id, p, sizeof(p));
}

static __attribute__((noinline)) uint8_t *flag_byte(void *instance, uint16_t id,
                                                    int record)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    uint8_t *flags = record ? nd_mbase_record_flag(m) : nd_mbase_active_flag(m);
    return &flags[id >> 3];
}

static __attribute__((noinline)) void flag_change(void *instance, uint16_t id,
                                                  int record, int set)
{
    uint8_t *byte = flag_byte(instance, id, record);
    uint8_t bit = (uint8_t)(1u << (id & 7u));
    *byte = set ? (uint8_t)(*byte | bit) : (uint8_t)(*byte & ~bit);
}

#ifdef __arm__
uint8_t get_activeflag_arm(uint16_t RecordId)
{
    void *instance = stategrid_arm_ctx();
#else
uint8_t get_activeflag(void *instance, uint16_t RecordId)
{
#endif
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

void nd_record_message_send(void *instance, uint16_t record_id)
{
    stategrid_record_enqueue((stategrid_context_t *)instance, record_id);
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
    return (mode == 1) ? id : (mode == -1 ? (uint16_t)(id + 1u) : 0u);
}

void send_event_mesg_pro(void *instance, void *task, uint16_t RecordId,
                         uint8_t *payload, int mode)
{
    (void)payload;
    uint16_t id = mode_id(RecordId, mode);
    if (id != 0u) {
        send_recordflag_mesg(instance, task, id, NULL);
    }
}

#ifdef __arm__
void record_event_no_mesg_pro_arm(uint16_t RecordId, uint8_t *payload, int mode)
{
    void *instance = stategrid_arm_ctx();
    void *task = NULL;
#else
void record_event_no_mesg_pro(void *instance, void *task, uint16_t RecordId,
                              uint8_t *payload, int mode)
{
#endif
    (void)task;
    (void)payload;
    uint16_t id = mode_id(RecordId, mode);
    if (id != 0u) {
        set_recordflag(instance, id);
        (void)recv_record_process(instance, id, NULL);
    }
}

__attribute__((noinline))
uint32_t sg_event_seq_read(void *instance, uint32_t sequence_index)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    uint16_t seq = (uint16_t)sequence_index;
    uint32_t slot = (uint32_t)(seq - MinuteFreeze1_seq);

    if (slot <= 7u) {
        return nd_mbase_minute_freeze_seq(m)[slot];
    }
    uint32_t sequence = 0u;
    (void)sg_param_read(instance, seq, &sequence, sizeof(sequence));
    return sequence;
}

__attribute__((noinline))
void sg_event_seq_write(void *instance, uint32_t sequence_index,
                        uint32_t sequence, int persist_minute)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    uint16_t seq = (uint16_t)sequence_index;
    uint32_t slot = (uint32_t)(seq - MinuteFreeze1_seq);

    if (slot <= 7u) {
        uint32_t *seq_ptr = &nd_mbase_minute_freeze_seq(m)[slot];
        *seq_ptr = sequence;
        if (persist_minute) {
            sg_persist_io(instance,
                          nd_mbase_offset_minute_freeze_seq() + slot * 4u,
                          (uint8_t *)seq_ptr, 4u, 1u);
        }
    } else {
        (void)sg_param_write(instance, seq, &sequence, sizeof(sequence));
    }
}

static __attribute__((noinline)) int sg_log_peek(
    void *ctx, uint32_t save_index, uint8_t *buf, struct circular_info_t *ci)
{
    memset(ci, 0, sizeof(*ci));
    ci->end_mark = 0xFFFFFFFFu;
    return nd_log_output_port(ctx, save_index, buf, 1u, ci);
}

static void active_cmd_update(struct mbase_control_block_t *m, uint16_t set,
                              uint16_t clear)
{
    nd_mbase_active_report_CMDtype(m) =
        (uint16_t)((nd_mbase_active_report_CMDtype(m) | set) & ~clear);
}

static __attribute__((noinline)) int event_lookup_info(
    void *ctx, uint16_t record_id, nd_event_catalog_entry_t *entry,
    struct record_storage_id_info_t *info)
{
    if (!nd_event_catalog_lookup(record_id, entry)) {
        return -1;
    }
    return get_record_id_info(ctx, entry->oad, info);
}

/* -------------------------------------------------------------------------
 * Event data port (event_data_port.h)
 * ------------------------------------------------------------------------- */

static const uint8_t k_capture_kind[][2] = {
    { MeterWrS, 0x11u },
    { MeterWrR, 0x32u },
    { SetTimeS, 0x50u },
    { BroadcastTimeS, 0x50u },
    { MeterWr645S, 0x21u },
    { MeterWr645R, 0x42u },
};

int nd_event_record_mode(void *ctx, uint16_t record_id, uint8_t *mode)
{
    nd_event_catalog_entry_t entry;

    (void)ctx;
    if (!nd_event_catalog_lookup(record_id, &entry)) {
        return -1;
    }
    *mode = entry.mode;
    return 0;
}

int nd_event_record_slot(void *ctx, uint16_t record_id, uint32_t *save_index)
{
    nd_event_catalog_entry_t entry;
    struct record_storage_id_info_t info;

    if (event_lookup_info(ctx, record_id, &entry, &info) <= 0) {
        return -1;
    }
    *save_index = info.save_index;
    return 0;
}

int nd_event_capture_list(void *ctx, uint16_t record_id, uint32_t *list,
                          uint8_t capacity)
{
    nd_event_catalog_entry_t entry;

    if (capacity == 0u || !nd_event_catalog_lookup(record_id, &entry)) {
        return -1;
    }
    uint32_t *dst = (capacity <= 50u && ctx != NULL)
                        ? ((stategrid_context_t *)ctx)->work.work.record.captures
                        : list;
    dst[0] = 0u;
    (void)get_capture_list(ctx, entry.oad, dst, 3u);
    if (dst[0] > (uint32_t)(capacity - 1u)) {
        dst[0] = (uint32_t)(capacity - 1u);
    }
    if (dst != list) {
        memcpy(list, dst, (size_t)(dst[0] + 1u) * sizeof(uint32_t));
    }
    return 0;
}

int nd_event_capture_value(void *ctx, uint16_t record_id,
                           uint32_t capture_key, uint8_t mode,
                           const uint8_t *payload, uint8_t *out,
                           uint16_t capacity)
{
    stategrid_context_t *sg = ctx;
    if (sg == NULL) {
        return -1;
    }
    uint8_t *tmpbuf = sg->work.work.record.capture_value;
    if (capacity > STG_EVENT_CAPTURE_VALUE_MAX) {
        capacity = STG_EVENT_CAPTURE_VALUE_MAX;
    }
    uint8_t km = 0x02u;
    for (uint8_t i = 0u; i < 6u; i++) {
        if (k_capture_kind[i][0] == record_id) {
            km = k_capture_kind[i][1];
            break;
        }
    }
    uint32_t obj = nd_record_capture_oad(
        (nd_record_capture_kind_t)(km & 0x0Fu), capture_key,
        nd_mbase_MeterWr_SetTime_flag(MBASE_OF(ctx)) == 0x5Au);
    uint8_t visible = nd_record_capture_visible(mode, obj,
                                                (nd_record_kind_t)(km >> 4));
    uint8_t wr_flag = (uint8_t)(mode != ND_EVENT_MODE_END || visible);
    int16_t len = 0;
    uint8_t *des = tmpbuf;
    uint8_t *src = out;
    enum format_conversion_mode fmt = RFC_GET_STORE_LEN;

    if (visible) {
        if (payload != NULL
            && obj == buf_to_uint32_msb((uint8_t *)(uintptr_t)payload)) {
            len = (int16_t)payload[4];
            if (len > (int16_t)STG_EVENT_CAPTURE_VALUE_MAX) {
                len = 0;
            } else {
                memcpy(tmpbuf, &payload[5], (size_t)len);
            }
        }
        if (len == 0) {
            len = (int16_t)nd_sg698_read_oad(ctx, obj, tmpbuf, capacity);
        }
        des = out;
        src = tmpbuf;
        fmt = RFC_WRITE;
    } else {
        len = nd_size(ctx, tmpbuf, obj);
    }
    if (len > 0 && (!visible || len < (int16_t)STG_EVENT_CAPTURE_VALUE_MAX)) {
        int ret = record_change_format(ctx, des, src, obj, 0u, fmt);
        if (ret >= 0) {
            len = (int16_t)ret;
        } else if (visible) {
            memcpy(out, tmpbuf, (size_t)len);
        }
    }
    if (len > 0) {
        if (wr_flag && (uint16_t)len > capacity) {
            return -1;
        }
        if (!visible && wr_flag) {
            memset(out, 0xFF, (size_t)len);
        }
        return len;
    }
    if (wr_flag) {
        if (capacity == 0u) {
            return -1;
        }
        out[0] = 0u;
    }
    return 1;
}

static void sg_seq_next(void *ctx, uint32_t seq_idx, uint8_t *out)
{
    uint32_t sequence = sg_event_seq_read(ctx, seq_idx);
    mem_swap_cpy(out, (uint8_t *)&sequence, 4u);
    sg_event_seq_write(ctx, seq_idx, sequence + 1u, 0);
}

int nd_event_sequence_next(void *ctx, uint16_t record_id, uint8_t *out)
{
    nd_event_catalog_entry_t entry;
    struct record_storage_id_info_t info;

    if (event_lookup_info(ctx, record_id, &entry, &info) <= 0) {
        return -1;
    }
    sg_seq_next(ctx, info.sequence_index, out);
    return 0;
}

int nd_event_report_committed(void *ctx, uint16_t record_id)
{
    struct mbase_control_block_t *m = MBASE_OF(ctx);
    nd_event_catalog_entry_t entry;

    if (!nd_event_catalog_lookup(record_id, &entry)) {
        return -1;
    }
    uint32_t oad = entry.oad;
    if (entry.mode == ND_EVENT_MODE_START) {
        report_645state_judge(ctx, oad);
        oad |= 1u << 13;
    } else {
        oad |= 4u << 13;
    }
    stategrid_report_3320_list_add(ctx, oad);

    if (record_id == PowerOffS || record_id == PowerOffE) {
        uint32_t off = nd_mbase_offset_power_on_sec_accum();
        uint32_t limit = nd_mbase_active_report_sec_limit(m);
        uint32_t val = nd_mbase_power_on_sec_accum(m);
        uint8_t is_start = (uint8_t)(record_id == PowerOffS);

        if (!is_start) {
            val = 0u;
            sg_persist_io(ctx, off, (uint8_t *)&val, 4u, 0u);
        }
        uint8_t expired = (uint8_t)(val >= limit);
        if (!is_start
            || (((stategrid_context_t *)ctx)->ac_power_status == ND_WIRE_POWER_ON
                && expired)) {
            active_cmd_update(
                m,
                is_start ? ACTIVE_REPORT_3011_START
                         : (expired ? ACTIVE_REPORT_3011_END : 0u),
                is_start ? ACTIVE_REPORT_3011_END : ACTIVE_REPORT_3011_START);
            if (expired) {
                dl698_report_retry_clear(
                    ctx, is_start ? R_3011_START : R_3011_END);
            }
            if (!is_start) {
                val = 0u;
            }
            sg_persist_io(ctx, off, (uint8_t *)&val, 4u, 1u);
        }
    }
    return 0;
}

int nd_event_report_commit_post(void *ctx, uint16_t record_id)
{
    stategrid_context_t *sg = ctx;

    if (sg == NULL) {
        return -1;
    }
    uint8_t *ht = &sg->work.commit_head;
    uint8_t next = (uint8_t)((ht[0] + 1u) & (STG_REPORT_COMMIT_QUEUE - 1u));
    if (next == ht[1]) {
        ht[1] = (uint8_t)((ht[1] + 1u) & (STG_REPORT_COMMIT_QUEUE - 1u));
    }
    sg->work.commit_id[ht[0]] = record_id;
    ht[0] = next;
    return 1;
}

int __attribute__((noinline)) nd_event_report_commit_step(void *ctx)
{
    stategrid_context_t *sg = ctx;

    if (sg == NULL) {
        return 0;
    }
    uint8_t *ht = &sg->work.commit_head;
    if (ht[1] == ht[0]) {
        return 0;
    }
    uint16_t record_id = sg->work.commit_id[ht[1]];
    ht[1] = (uint8_t)((ht[1] + 1u) & (STG_REPORT_COMMIT_QUEUE - 1u));
    return nd_event_report_committed(ctx, record_id);
}

int nd_event_record_id_from_oad(void *ctx, uint32_t oad, uint16_t *record_id)
{
    nd_event_catalog_entry_t entry;

    (void)ctx;
    for (uint16_t id = 0u; id < RECORD_ID_END; id++) {
        if (nd_event_catalog_lookup(id, &entry)
            && (((entry.oad ^ oad) & 0xFFFFE000u) == 0u)) {
            *record_id = id;
            return 0;
        }
    }
    return -1;
}

int nd_event_clear_info(void *ctx, uint16_t record_id,
                        nd_event_clear_info_t *out)
{
    nd_event_catalog_entry_t entry;
    struct record_storage_id_info_t info;

    if (event_lookup_info(ctx, record_id, &entry, &info) < 0) {
        return -1;
    }
    out->save_index = info.save_index;
    out->sequence_index = info.sequence_index;
    out->acc_time = info.acc_time;
    out->event_class = (uint8_t)((entry.oad >> 28) == 3u);
    return 0;
}

int nd_event_report_switch_cleared(void *ctx, uint16_t record_id)
{
    uint32_t bit = ((uint32_t)(record_id == SwitchOffS) + 1u) << 16;
    uint32_t *state = nd_mbase_report_2015state(MBASE_OF(ctx));

    for (uint8_t i = 0u; i < 4u; i++) {
        state[i] &= ~bit;
    }
    report_stat_reset_from_698(ctx, bit);
    return 0;
}

int nd_event_report_poll(void *ctx)
{
    stategrid_report_2015_state_judge(ctx);
    return 0;
}

int nd_event_report_state_clear(void *ctx)
{
    report_645stat_clear(ctx);
    stategrid_report_2015_state_clear(ctx);
    return 0;
}

int nd_event_close_payload(void *ctx, const struct tm *when, uint8_t *out,
                           uint16_t capacity)
{
    (void)ctx;
    if (out == NULL || when == NULL || capacity < 13u) {
        return -1;
    }
    sg_datetime_payload(0x20200200u, when, 0, out);
    return 13;
}

int nd_event_active_report_clear(void *ctx)
{
    active_cmd_update(MBASE_OF(ctx), 0u,
                      ACTIVE_REPORT_3011_END | ACTIVE_REPORT_3011_START);
    return 0;
}

/* -------------------------------------------------------------------------
 * Unified record capture & commit
 * ------------------------------------------------------------------------- */

__attribute__((noinline))
#ifdef __arm__
int recv_record_process_arm(uint16_t record_id, uint8_t *payload)
{
    void *instance = stategrid_arm_ctx();
#else
int recv_record_process(void *instance, uint16_t record_id, uint8_t *payload)
{
#endif
    if (instance == NULL) {
        return 0;
    }
    stategrid_context_t *sg = instance;
    uint8_t *data_buff = sg->work.work.record.data;
    uint32_t *capture = sg->work.work.record.captures;
    uint16_t remain = (uint16_t)STG_EVENT_RECORD_MAX;
    nd_event_catalog_entry_t entry;
    struct record_storage_id_info_t info;

    memset(data_buff, 0, STG_EVENT_RECORD_MAX);
    if (!nd_event_catalog_lookup(record_id, &entry)) {
        return 0;
    }
    if (get_record_id_info(instance, entry.oad, &info) <= 0) {
        return -1;
    }
    uint8_t mode = entry.mode;
    uint32_t save_index = info.save_index;
    capture[0] = 0u;
    (void)get_capture_list(instance, entry.oad, capture, 3u);
    if (capture[0] > (uint32_t)(STG_EVENT_CAPTURE_SLOTS - 1u)) {
        capture[0] = STG_EVENT_CAPTURE_SLOTS - 1u;
    }
    uint8_t *p = data_buff;
    if (mode == ND_RECORD_CAPTURE_END_MODE) {
        struct circular_info_t ci;
        if (sg_log_peek(instance, save_index, p, &ci) < 0 || ci.valid_num == 0u) {
            return -1;
        }
        ci.curr_num = (uint16_t)(ci.valid_num - 1u);
        if (nd_log_output_port(instance, save_index, p, ci.unit_size, &ci) < 0) {
            return -1;
        }
    }
    uint8_t count = (uint8_t)capture[0];
    for (uint8_t i = 0u; i < count; i++) {
        int ret = nd_event_capture_value(instance, record_id, capture[1u + i],
                                         mode, payload, p, remain);
        if (ret < 0 || (uint16_t)ret > remain) {
            return -1;
        }
        p += ret;
        remain = (uint16_t)(remain - (uint16_t)ret);
    }
    uint16_t captured = (uint16_t)(p - data_buff);
    if (mode == ND_RECORD_CAPTURE_END_MODE) {
        (void)nd_log_append_revise_port(instance, save_index, data_buff, 0u,
                                        captured);
    } else {
        sg_seq_next(instance, info.sequence_index, data_buff + 1);
        (void)nd_log_append_port(instance, save_index, data_buff, captured);
    }
    if ((uint8_t)(mode - ND_RECORD_CAPTURE_START_MODE) <= 1u
        && record_id != MeterWrR && record_id != MeterWr645S
        && record_id != MeterWr645R) {
        (void)nd_event_report_commit_post(instance, record_id);
    }
    if (record_id == BillFreeze) {
        struct mbase_control_block_t *m = MBASE_OF(instance);
        if (nd_mbase_first_MbillDay_flag(m) == 0x5Au) {
            if (metering_energy_clear_month(
                    metering_energy_ledger_from_instance(instance)) == 0) {
                (void)Save_EC2(instance, 1);
            }
            nd_mbase_first_MbillDay_flag(m) = 0u;
        }
    }
    clr_recordflag(instance, record_id);
    return 1;
}

int sync_data_event(void *instance, uint16_t record_id)
{
    (void)recv_record_process(instance, record_id, (uint8_t *)init_zero_pool);
    return 0;
}

/* -------------------------------------------------------------------------
 * Programming lists (698 & 645)
 * ------------------------------------------------------------------------- */

typedef struct {
    uint16_t list_id;
    uint8_t record_id;
    uint8_t is_645;
} program_list_t;

static const program_list_t k_program_lists[2] = {
    { MeterWr_List, MeterWrS, 0u },
    { MeterWr645_List, MeterWr645S, 1u },
};

static __attribute__((noinline)) int program_list_clear(void *instance,
                                                        uint8_t idx)
{
    uint8_t buf[52];

    memset(buf, 0xFF, sizeof(buf));
    buf[0] = 0x01u;
    buf[1] = 0u;
    return sg_param_write(instance, k_program_lists[idx].list_id,
                          buf, sizeof(buf));
}

static __attribute__((noinline)) int program_list_update(
    void *instance, uint8_t idx, uint32_t oad, uint8_t tag, uint8_t *out_cnt)
{
    const program_list_t *list = &k_program_lists[idx];
    uint8_t buf[52];

    if (sg_param_read(instance, list->list_id, buf, sizeof(buf)) < 0) {
        (void)program_list_clear(instance, idx);
        memset(buf, 0xFF, sizeof(buf));
        buf[0] = 0x01u;
        buf[1] = 0u;
    }
    uint8_t cnt = buf[1];
    if (cnt > ND_PROGRAM_LIST_CAPACITY) {
        cnt = 0u;
    } else if (cnt == ND_PROGRAM_LIST_CAPACITY) {
        cnt = ND_PROGRAM_LIST_CAPACITY - 1u;
    }
    memmove(&buf[7], &buf[2], sizeof(buf) - 7u);
    buf[2] = tag;
    uint32_to_buf_msb(oad, buf + 3);
    buf[1] = (uint8_t)(cnt + 1u);
    int ret = sg_param_write(instance, list->list_id, buf, sizeof(buf));
    if (cnt == 0u) {
        uint8_t sets_time = list->is_645
                                ? nd_program_list_sets_time_645(oad)
                                : nd_program_list_sets_time_698(oad);
        nd_mbase_MeterWr_SetTime_flag(MBASE_OF(instance)) =
            sets_time ? 0x5Au : 0u;
    }
    *out_cnt = cnt;
    return ret;
}

static __attribute__((noinline)) int program_list_add(
    void *instance, uint8_t idx, uint32_t oad, uint8_t tag)
{
    uint8_t cnt = 0u;
    int ret = program_list_update(instance, idx, oad, tag, &cnt);
    record_event_no_mesg_pro(instance, NULL, k_program_lists[idx].record_id,
                             NULL, cnt == 0u ? 1 : -1);
    return ret < 0 ? ret : 1;
}

int MeterWr_obj_list_clear(void *instance, void *task, void *mesg)
{
    (void)task;
    (void)mesg;
    return program_list_clear(instance, 0u);
}

int MeterWr_obj_list_add(void *instance, void *task, void *mesg, uint32_t oad,
                         uint8_t tag)
{
    (void)task;
    (void)mesg;
    return program_list_add(instance, 0u, oad, tag);
}

int MeterWr645_obj_list_clear(void *instance, void *task, void *mesg)
{
    (void)task;
    (void)mesg;
    return program_list_clear(instance, 1u);
}

int trigger_MeterWr645_record(void *instance, uint32_t DI645, uint8_t tag)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);

    if (nd_mbase_factor_mode(m) || (DI645 == 0xA8000100u)) {
        return 1;
    }
    (void)program_list_add(instance, 1u, DI645, tag);
    if (nd_mbase_metertype(m) & F_Password_En) {
        (void)program_list_clear(instance, 1u);
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * Clear & reset paths
 * ------------------------------------------------------------------------- */

#ifdef __arm__
int clr_last_bill_time_arm(uint32_t ID)
{
    void *instance = stategrid_arm_ctx();
#else
int clr_last_bill_time(void *instance, uint32_t ID)
{
#endif
    return sg_param_write(instance, (uint16_t)ID, init_zero_pool, 6u);
}

static void clr_bill_times(void *instance)
{
    (void)clr_last_bill_time(instance, LastBillingTime);
    (void)clr_last_bill_time(instance, LastDayFreezTime);
}

static __attribute__((noinline)) int clr_record_id(void *instance,
                                                   uint16_t record_id)
{
    nd_event_catalog_entry_t entry;
    struct record_storage_id_info_t info;

    if (instance == NULL
        || event_lookup_info(instance, record_id, &entry, &info) < 0) {
        return -1;
    }
    struct mbase_control_block_t *m = MBASE_OF(instance);
    (void)nd_log_clean_port(instance, info.save_index);
    sg_event_seq_write(instance, info.sequence_index, 0u, 1);
    if (info.acc_time != NULL) {
        *info.acc_time = 0u;
    }
    uint16_t id = (uint16_t)info.save_index;
    clr_recordflag(instance, id);
    if ((entry.oad >> 28) == 3u) {
        clr_activeflag(instance, id);
        clr_event_duration(instance, id);
    }
    if (record_id == MeterWrS || record_id == MeterWr645S) {
        (void)program_list_clear(instance, record_id == MeterWr645S);
    } else if ((uint16_t)(record_id - SwitchOffS) <= 1u) {
        (void)nd_event_report_switch_cleared(instance, record_id);
    } else if (record_id == RTCErrS) {
        (void)sg_param_write(instance, LastBroadcastTimeERR, init_zero_pool, 3u);
        nd_mbase_RTCErrS_status(m) = 0u;
    } else if ((uint16_t)(record_id - DayFreeze) <= 1u) {
        (void)clr_last_bill_time(instance, record_id == DayFreeze
                                               ? LastDayFreezTime
                                               : LastBillingTime);
    }
    return 1;
}

static __attribute__((noinline)) int sg_clr_by_oad(
    void *instance, uint32_t oad, uint8_t cascade_min)
{
    uint16_t record_id;

    if (instance == NULL
        || nd_event_record_id_from_oad(instance, oad, &record_id) < 0) {
        return -1;
    }
    if (cascade_min && record_id >= MinuteFreeze1
        && record_id <= MinuteFreeze8) {
        int ret = 1;
        for (uint16_t id = record_id; id <= MinuteFreeze8; id++) {
            ret = clr_record_id(instance, id);
        }
        return ret;
    }
    return clr_record_id(instance, record_id);
}

int clr_record(void *instance, uint32_t oad)
{
    return sg_clr_by_oad(instance, oad, 0u);
}

int modify_capture_clr_pro(void *instance, uint32_t oad)
{
    return sg_clr_by_oad(instance, oad, 1u);
}

static const uint8_t k_freeze_clear_ids[] = {
    MinuteFreeze1, MinuteFreeze2, MinuteFreeze3, MinuteFreeze4,
    MinuteFreeze5, MinuteFreeze6, MinuteFreeze7, MinuteFreeze8,
    HourFreeze, DayFreeze, BillFreeze, MonthFreeze, SeasonTabCutFreeze,
    DayTabCutFreeze, StepCutFreeze, InstantFreeze,
};

static const uint8_t k_event_clear_ids[] = {
    OverCurrentAS, PowerOffS, MeterWrS, MeterClrS, EventClrS, SetTimeS,
    DayTabWrS, SeasonTabWrS, WeekTabWrS, BillDayWrS, CoverOpenS, SwitchOffS,
    SwitchOnS, HolidayWrS, ActCombWrS, SecretKeyWrS, SwitchErrS,
    PowerAbnormalS, RTCErrS, EmuErrS, BroadcastTimeS, ZeroLineErrS,
    MeterWr645S,
};

static __attribute__((noinline)) int clear_ids(
    void *instance, const uint8_t *ids, uint8_t num, uint8_t skip_clear)
{
    for (uint8_t i = 0u; i < num; i++) {
        if (skip_clear && (ids[i] == MeterClrS || ids[i] == EventClrS)) {
            continue;
        }
        if (clr_record_id(instance, ids[i]) < 0) {
            return -1;
        }
    }
    return 1;
}

int event_clr(void *instance)
{
    int ret = clear_ids(instance, k_event_clear_ids,
                        (uint8_t)sizeof(k_event_clear_ids), 1u);
    (void)nd_event_report_state_clear(instance);
    return ret;
}

int freeze_clr(void *instance)
{
    return clear_ids(instance, k_freeze_clear_ids,
                     (uint8_t)sizeof(k_freeze_clear_ids), 0u);
}

__attribute__((noinline))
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
    (void)freeze_clr(instance);
    (void)event_clr(instance);
    (void)clr_record_id(instance, EventClrS);
    clr_bill_times(instance);
    if (nd_mbase_factor_mode(m) == true) {
        (void)clr_record_id(instance, MeterClrS);
        (void)sg_param_write(instance, Bat_UseTime, init_zero_pool, 4u);
    }
    nd_mbase_disp_borrow(m) = 0u;
    nd_mbase_sta(m) &= F_RemoteRelayOn;
    nd_mbase_cmd_errstate(m) = 0u;
    mac_suspend_reset(instance);
    nd_mbase_password_err_cnt(m) = 0u;
    nd_mbase_cmd_dostate(m) = 0u;
    nd_mbase_meterclear(m) = 0x5Au;
    return saved;
}

/* -------------------------------------------------------------------------
 * Table-driven event judges (normal, low-power, power-on)
 * ------------------------------------------------------------------------- */

/* kind: 0=over_current, 1=power_off, 2=(sts==0x5A), 3=switch_err,
 *       4=skip, 5=(sts!=0), 6=neutral_current
 * deb:  <0x80 constant seconds; >=0x80 index into dpara[]
 * aux:  bits0..2 = sts[] index, bit7 = no accumulated-time slot */
typedef struct {
    uint8_t id;
    uint8_t deb;
    uint8_t kind;
    uint8_t aux;
} sg_ev_desc_t;

static const sg_ev_desc_t k_ev_desc[8] = {
    { OverCurrentAS,  0x80u | 0u, 0u, 0u },
    { PowerOffS,      4u,         1u, 0u },
    { CoverOpenS,     2u,         2u, 0u },
    { SwitchErrS,     3u,         3u, 1u },
    { PowerAbnormalS, 0u,         4u, 0u },
    { EmuErrS,        0x80u | 4u, 2u, 4u },
    { RTCErrS,        0u,         5u, 0x80u | 5u },
    { ZeroLineErrS,   0x80u | 6u, 6u, 0u },
};

void clr_event_duration(void *instance, uint16_t RecordId)
{
    uint8_t *base = (uint8_t *)MBASE_OF(instance);

    for (uint8_t i = 0u; i < 8u; i++) {
        if (k_ev_desc[i].id == RecordId) {
            base[EVENT_DUR_OFF + i] = 0u;
            return;
        }
    }
}

static uint32_t sg_abs_i32(int32_t v)
{
    return v < 0 ? (uint32_t)(-(v + 1)) + 1u : (uint32_t)v;
}

static __attribute__((noinline)) nd_event_transition_t sg_debounce_tick(
    uint8_t *dur_p, uint8_t *active_p, uint8_t deb, uint8_t cond)
{
    nd_event_duration_view_t dv = { *dur_p, *active_p };
    nd_event_transition_t r = nd_event_duration_step(
        (nd_event_duration_t *)(void *)&dv, deb, cond);
    *dur_p = dv.duration;
    *active_p = dv.active;
    return r;
}

__attribute__((noinline))
int event_pro(void *instance, void *pipeline, void *mesg)
{
    (void)mesg;
    struct mbase_control_block_t *m = MBASE_OF(instance);
    uint8_t *base = (uint8_t *)m;
    const uint8_t *dpara = base + EVENT_DPARA_OFF;
    const uint8_t *sts = base + EVENT_STS_OFF;
    uint32_t *acc_base = (uint32_t *)(void *)(base + EVENT_ACC_OFF);
    uint8_t acc_slot = 0u;

    for (uint8_t i = 0u; i < 8u; i++) {
        const sg_ev_desc_t *d = &k_ev_desc[i];
        uint32_t *acc = (d->aux & 0x80u) ? NULL : &acc_base[acc_slot++];
        if (d->kind == 4u) {
            continue;
        }
        uint8_t deb = (d->deb & 0x80u) ? dpara[d->deb & 7u] : d->deb;
        uint8_t cond = 0u;
        uint8_t hold = 0u;

        if (d->kind == 2u) {
            cond = (uint8_t)(sts[d->aux & 7u] == ND_WIRE_STATUS_SET);
        } else if (d->kind == 5u) {
            cond = sts[d->aux & 7u];
        } else if (d->kind == 3u) {
            cond = sts[1];
            hold = (uint8_t)(cond != 0u && nd_mbase_relayerr_record(m) != 0x5Au);
        } else if (d->kind == 1u) {
            cond = (uint8_t)(nd_mbase_voltage_ac(m) < nd_mbase_volt_60(m));
        } else if (d->kind == 0u) {
            uint32_t th = nd_mbase_OverCurrent_threshold(m) / 10u;
            cond = (uint8_t)(th != 0u && nd_mbase_current_l(m) > (int32_t)th);
        } else {
            uint32_t p = sg_abs_i32(nd_mbase_current_l(m));
            uint32_t n = sg_abs_i32(nd_mbase_current_n(m));
            uint32_t big = p > n ? p : n;
            uint32_t diff = p > n ? p - n : n - p;
            uint32_t min_c = nd_mbase_ZeroLineErrS_Current_threshold(m) / 10u;
            uint16_t rate_th = nd_mbase_ZeroLineErrS_rate_threshold(m);
            cond = (uint8_t)(rate_th != 0u && (p >= min_c || n >= min_c)
                             && big != 0u
                             && (uint64_t)diff * 10000u
                                    >= (uint64_t)(rate_th + 1u) * big);
        }

        uint8_t active = get_activeflag(instance, d->id);
        nd_event_transition_t r = hold ? ND_EVENT_NONE
                                       : sg_debounce_tick(&base[EVENT_DUR_OFF + i],
                                                          &active, deb, cond);
        if (active && acc != NULL) {
            (*acc)++;
        }
        if (r != ND_EVENT_NONE) {
            if (d->kind == 3u) {
                nd_mbase_relayerr_record(m) = 0u;
            }
            flag_change(instance, d->id, 0, r == ND_EVENT_STARTED);
            send_event_mesg_pro(instance, pipeline, d->id, NULL, (int)r);
        }
    }
    (void)nd_event_report_poll(instance);
    return 1;
}

static __attribute__((noinline)) void low_power_record(
    void *instance, uint16_t id, uint8_t is_end)
{
    flag_change(instance, (uint16_t)(id - is_end), 0, !is_end);
    nd_mbase_pd_active_flag_update(MBASE_OF(instance)) = 0x5Au;
    (void)recv_record_process(instance, id, NULL);
}

__attribute__((noinline))
int event_LowPower_pro(void *instance, void *pipeline, void *mesg)
{
    (void)pipeline;
    (void)mesg;
    struct mbase_control_block_t *m = MBASE_OF(instance);
    uint8_t *pd = (uint8_t *)m + nd_mbase_offset_pd_cover_EndRecord_flag();
    uint32_t *low = (uint32_t *)(void *)((uint8_t *)m
                                         + nd_mbase_offset_PowerOffS_time_low_power_cnt());
    pd[1] = 0u;

    uint8_t active = get_activeflag(instance, PowerOffS);
    if (!active && ((stategrid_context_t *)instance)->ac_power_off_sec_cnt == 1u) {
        low_power_record(instance, PowerOffS, 0u);
        active = 1u;
    }
    if (active) {
        low[0]++;
    }

    if (get_activeflag(instance, PowerAbnormalS)) {
        low[2]++;
    } else if (nd_mbase_power_abnormal_tick(m) == 5u
               && nd_mbase_PowerAbnormalS_status(m) == ND_WIRE_STATUS_SET) {
        low_power_record(instance, PowerAbnormalS, 0u);
        low[2]++;
    }

    if (pd[0] != 0x5Au) {
        uint8_t act = get_activeflag(instance, CoverOpenS);
        nd_event_transition_t tr = sg_debounce_tick(
            &nd_mbase_CoverOpenS_duration(m), &act, 2u,
            (uint8_t)(nd_mbase_CoverOpenS_status(m) == ND_WIRE_STATUS_SET));
        if (act) {
            low[1]++;
        }
        if (tr == ND_EVENT_STARTED) {
            low_power_record(instance, CoverOpenS, 0u);
        } else if (tr == ND_EVENT_ENDED) {
            pd[0] = 0x5Au;
            low_power_record(instance, CoverOpenE, 1u);
        }
    }
    if (pd[1] == 0x5Au) {
        sg_persist_io(instance, nd_mbase_offset_active_flag(),
                      nd_mbase_active_flag(m), 50u, 1u);
    }
    return true;
}

int event_poweroff_save(void *instance, void *pipeline, void *mesg)
{
    (void)pipeline;
    (void)mesg;
    nd_mbase_pd_cover_EndRecord_flag(MBASE_OF(instance)) = 0u;
    return 1;
}

static const uint8_t k_power_grid_close_ids[5] = {
    OverCurrentAS, SwitchErrS, EmuErrS, ZeroLineErrS, PowerAbnormalS,
};

int event_PowerOn_pro(void *instance, void *pipeline, void *mesg)
{
    (void)pipeline;
    (void)mesg;
    struct mbase_control_block_t *m = MBASE_OF(instance);
    stategrid_context_t *ctx = (stategrid_context_t *)instance;
    uint8_t payload[13];

    (void)nd_event_active_report_clear(instance);
    for (uint8_t i = 0u; i < 5u; i++) {
        uint16_t id = k_power_grid_close_ids[i];
        uint32_t save_index;
        if (!get_activeflag(instance, id)
            || nd_event_record_slot(instance, id, &save_index) < 0) {
            continue;
        }
        const struct tm *when = (id == PowerAbnormalS)
                                    ? &ctx->time
                                    : &nd_mbase_powerdown_tm(m);
        sg_datetime_payload(0x20200200u, when, 0, payload);
        clr_activeflag(instance, id);
        clr_event_duration(instance, id);
        (void)recv_record_process(instance, (uint16_t)(id + 1u), payload);
    }
    uint8_t *base = (uint8_t *)m;
    uint32_t *low = (uint32_t *)(void *)(base + nd_mbase_offset_PowerOffS_time_low_power_cnt());
    uint32_t *acc = (uint32_t *)(void *)(base + EVENT_ACC_OFF);
    for (uint8_t i = 0u; i < 3u; i++) {
        acc[i == 2u ? 4u : (uint8_t)(i + 1u)] += low[i];
        low[i] = 0u;
    }
    return true;
}

/* -------------------------------------------------------------------------
 * MAC suspension & RTC power-on / power-down helpers
 * ------------------------------------------------------------------------- */

static __attribute__((noinline)) void mac_run(void *instance, int add)
{
    stategrid_context_t *ctx = instance;
    struct mbase_control_block_t *m = MBASE_OF(instance);
    const struct tm *t = &ctx->time;
    uint8_t *mac = (uint8_t *)m + nd_mbase_offset_mac_err_cnt();
    uint8_t day = (uint8_t)t->tm_mday;
    uint8_t mon = (uint8_t)(t->tm_mon + 1);
    uint8_t yr = (uint8_t)t->tm_year;

    if (add) {
        if (mac[0] < 200u && ++mac[0] == 200u) {
            nd_mbase_mac_suspend_state(m) = 1u;
            mac[1] = day;
            mac[2] = mon;
            mac[3] = yr;
        }
        return;
    }
    uint8_t midnight = (uint8_t)((t->tm_hour | t->tm_min | t->tm_sec) == 0);
    uint8_t date_chg = (uint8_t)(mac[1] != 0u
                                 && (mac[1] != day || mac[2] != mon
                                     || mac[3] != yr));
    if (mac[0] != 0u && (midnight || date_chg)) {
        mac[0] = 0u;
    }
    if (midnight) {
        mac[4] = 0u;
    }
    nd_mbase_mac_suspend_state(m) = (uint8_t)(mac[0] == 200u);
}

void mac_err_cnt_add(void *instance)
{
    mac_run(instance, 1);
}

void mac_suspend_sec_pro(void *instance, void *task)
{
    (void)task;
    mac_run(instance, 0);
}

void mac_suspend_reset(void *instance)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);

    nd_mbase_mac_suspend_state(m) = false;
    memset(&nd_mbase_mac_err_cnt(m), 0, 4u);
}

int save_RtcBat_work_time(void *instance)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    uint32_t bat_time = 0u;

    (void)sg_param_read(instance, Bat_UseTime, &bat_time, 4u);
    bat_time += nd_mbase_battery_used_time_cnt(m);
    (void)sg_param_write(instance, Bat_UseTime, &bat_time, 4u);
    nd_mbase_battery_used_time_cnt(m) = 0u;
    return 0;
}

static void set_time_marker(void *instance, uint16_t id, const struct tm *time)
{
    uint8_t buf[7];

    sg_tm_to_wire7(time, 0, buf);
    (void)sg_param_write(instance, id, buf, sizeof(buf));
}

__attribute__((noinline))
int rtc_check_poweron(void *instance)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    struct tm *now = &((stategrid_context_t *)instance)->time;
    uint8_t settimebuf[7];
    struct tm temp_tm = nd_mbase_powerdown_tm(m);
    nd_datetime_t value;

    if (!rtc_tm_valid(&temp_tm)) {
        value = (nd_datetime_t){ 8u, 8u, 8u, 8u, 9u, 2022u };
        sg_dt_to_tm(&value, &temp_tm);
    }
    uint32_t now_sec = rtc_mktime(now);
    uint32_t pd_sec = rtc_mktime(&temp_tm);
    if (rtc_tm_valid(now) && now_sec >= pd_sec
        && (now_sec - pd_sec) <= ND_RTC_POWERON_MAX_GAP_SECONDS) {
        return 1;
    }
    (void)record_rollback_after_set_time(instance, 0x5Au);
    set_time_marker(instance, BeforSetT_Time, now);
    set_time_marker(instance, AfterSetT_Time, &temp_tm);
    (void)record_rollback_after_set_time(instance, 0u);
    sg_tm_to_dt(&temp_tm, &value);
    nd_calendar_to_rtc_bcd(&value, settimebuf);
    settimebuf[6] = nd_calendar_weekday(value.day, value.month, value.year);
    write_mcu_rtc(0, settimebuf, 7);
    read_mcu_rtc(0x00, now);
    nd_mbase_RTCErrS_status(m) = 1u;
    clr_bill_times(instance);
    return -1;
}

void write_powerdown_time(void *instance)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);

    nd_mbase_powerdown_tm(m) = ((stategrid_context_t *)instance)->time;
    sg_persist_io(instance, nd_mbase_offset_powerdown_tm(),
                  (uint8_t *)&nd_mbase_powerdown_tm(m),
                  (uint16_t)sizeof(struct tm), 1u);
}

void updata_powerdown_time(void *instance)
{
    const struct tm *t = &((stategrid_context_t *)instance)->time;

    if (t->tm_hour == 12 && t->tm_min == 1 && t->tm_sec == 35) {
        write_powerdown_time(instance);
    }
}

/* -------------------------------------------------------------------------
 * Freeze engine: sector sizing, rollback, periodic/bill/instant & backfill
 * ------------------------------------------------------------------------- */

int nd_freeze_record_size_sectors(void *instance, nd_freeze_key_t key,
                                  uint8_t *capture_ptr, uint8_t *depth_ptr)
{
    nd_freeze_record_info_t info;
    uint16_t sector_size[9];
    uint32_t sector = 0u;
    uint8_t minute = (uint8_t)(key.kind == ND_FREEZE_MINUTE);

    if (capture_ptr == NULL || sg_freeze_record_info(instance, key, &info) < 0) {
        return -1;
    }
    uint8_t scheme_num = minute ? 8u : 1u;
    uint32_t sector_max = info.on_flash
                              ? (info.area_bytes / ND_FREEZE_SECTOR_BYTES)
                              : info.area_bytes;
    for (uint8_t i = 0u; i < scheme_num; i++) {
        uint32_t offset = 0u;
        uint32_t depth = info.default_depth;
        if (sg_freeze_capture_bytes(instance, i, capture_ptr, &offset) < 0) {
            return -1;
        }
        if (depth_ptr != NULL) {
            depth = buf_to_uint16_msb(&depth_ptr[2u * i]);
        }
        if (minute) {
            sector_size[i] = info.on_flash ? (uint16_t)sector : 0u;
        }
        if (depth != 0u) {
            sector += nd_freeze_scheme_units(info.on_flash, offset, depth);
        }
    }
    if (sector > sector_max) {
        return -1;
    }
    if (minute) {
        sector_size[8] = (uint16_t)sector;
        (void)sg_param_write(instance, MinFrez_Sectors, sector_size, 18u);
    }
    return 1;
}

int freez_size_sectors_init(void *instance, nd_freeze_key_t key)
{
    nd_freeze_record_info_t info;
    uint8_t *tempbuf = ((stategrid_context_t *)instance)->work.work.record.data;
    uint8_t depth[1 + 2 * 15];

    if (sg_freeze_record_info(instance, key, &info) < 0
        || sg_param_read(instance, (uint16_t)info.capture_index, tempbuf, 200u) < 0
        || sg_param_read(instance, (uint16_t)info.depth_index, depth,
                         sizeof(depth)) < 0) {
        return -1;
    }
    return nd_freeze_record_size_sectors(instance, key, tempbuf, depth) < 0
               ? -1 : 1;
}

static void write_rollback_flag(void *instance, uint8_t value)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);

    nd_mbase_record_rollback_flag(m) = value;
    sg_persist_io(instance, nd_mbase_offset_record_rollback_flag(),
                  &nd_mbase_record_rollback_flag(m), 1u, 1u);
}

__attribute__((noinline))
int record_rollback_after_set_time(void *instance, uint8_t finish_check)
{
    uint32_t last_sec, curr_sec;

    if (finish_check == 0x5Au
        && nd_mbase_record_rollback_flag(MBASE_OF(instance)) != 0x5Au) {
        return 1;
    }
    if (sg_freeze_time_change_markers(instance, &last_sec, &curr_sec) < 0) {
        return -1;
    }
    if (curr_sec >= last_sec) {
        return 1;
    }
    if (finish_check != 0x5Au) {
        write_rollback_flag(instance, 0x5Au);
    }
    for (uint8_t i = 0u; i < 11u; i++) {
        nd_freeze_record_info_t info;
        if (ANA_GetStatus(ANA_STATUS_VDCINDROP)) {
            return 1;
        }
        nd_platform_watchdog_kick(instance);
        nd_freeze_key_t key = {
            (uint8_t)(i < 8u ? ND_FREEZE_MINUTE : ND_FREEZE_HOUR + i - 8u),
            (uint8_t)(i < 8u ? i : 0u),
        };
        if (sg_freeze_record_info(instance, key, &info) < 0) {
            continue;
        }
        uint16_t rollback = nd_log_append_rollback(
            instance, info.save_index, public_block_flash, last_sec, curr_sec);
        if (rollback > 0u) {
            uint8_t tmp[1];
            struct circular_info_t ci;
            uint32_t seq = sg_event_seq_read(instance, info.sequence_index);
            (void)sg_log_peek(instance, info.save_index, tmp, &ci);
            seq = (ci.valid_num != 0u && seq >= rollback)
                      ? (seq - rollback) : 0u;
            sg_event_seq_write(instance, info.sequence_index, seq, 1);
        }
    }
    write_rollback_flag(instance, 0u);
    return 1;
}

typedef struct {
    uint8_t kind;
    uint8_t schemes;
    uint16_t period_id;
    uint16_t unit_minutes;
} freeze_slot_t;

static const freeze_slot_t k_periodic_slots[3] = {
    { ND_FREEZE_MINUTE, 8u, MinuteFreeze_period, 1u },
    { ND_FREEZE_HOUR, 1u, HourFreeze_period, 60u },
    { ND_FREEZE_DAY, 1u, DayFreeze_period, 1440u },
};

static __attribute__((noinline)) void freeze_emit(
    void *instance, uint8_t kind, uint8_t scheme, uint16_t save_dt_id,
    const nd_datetime_t *now, const struct tm *when)
{
    if (save_dt_id != 0u) {
        sg_write_dt(instance, save_dt_id, now);
    }
    (void)sg_freeze_record_create(instance, (nd_freeze_key_t){ kind, scheme },
                                  when);
}

static void freeze_on_minute(void *instance, struct mbase_control_block_t *m,
                             const struct tm *time)
{
    nd_datetime_t now;
    sg_tm_to_dt(time, &now);
    uint32_t total_min = nd_calendar_total_minutes(&now);
    uint8_t start = 0u;
#if defined(UPGRADE_MODE) && defined(UPGRADE_MODE_LOCAL) && (UPGRADE_MODE == UPGRADE_MODE_LOCAL)
    if (nd_mbase_frz_min_start_dlysec(m) != 0u) {
        start = 1u;
    }
#endif
    if (total_min >= 1440u) {
        uint32_t mins = total_min - 1440u;
        for (uint8_t s = start; s < 3u; s++) {
            const freeze_slot_t *slot = &k_periodic_slots[s];
            if ((slot->kind >= ND_FREEZE_HOUR && time->tm_min != 0)
                || (slot->kind >= ND_FREEZE_DAY && time->tm_hour != 0)) {
                break;
            }
            uint8_t period[3 * 8];
            (void)sg_param_read(instance, slot->period_id, period,
                                (uint16_t)(3u * slot->schemes));
            for (uint8_t i = 0u; i < slot->schemes; i++) {
                uint16_t iv = buf_to_uint16_msb(&period[3u * i + 1u]);
                if (period[3u * i] != 0u && iv != 0u
                    && (mins % ((uint32_t)iv * slot->unit_minutes)) == 0u) {
                    freeze_emit(instance, slot->kind, i,
                                slot->kind == ND_FREEZE_DAY
                                    ? LastDayFreezTime : 0u,
                                &now, NULL);
                }
            }
        }
    }
    if (time->tm_min != 0) {
        return;
    }
    if (time->tm_hour == 0 && time->tm_mday == 1) {
        freeze_emit(instance, ND_FREEZE_MONTH, 0u, 0u, NULL, NULL);
    }
    nd_datetime_t last_bill;
    nd_freeze_bill_date_t bill[3];
    sg_read_dt(instance, LastBillingTime, &last_bill);
    (void)sg_param_read(instance, Balance_Time, bill, 6u);
    uint8_t mend = nd_calendar_days_in_month(now.month, now.year);
    uint32_t now_k = sg_dt_key(&now) >> 1;
    uint32_t last_k = sg_dt_key(&last_bill) >> 1;
    nd_mbase_first_MbillDay_flag(m) = 0u;
    for (uint8_t i = 0u; i < 3u; i++) {
        uint8_t d = bill[i].day;
        uint8_t h = bill[i].hour;
        if (d == 0u || d > 31u || h > 23u) {
            continue;
        }
        if (d > mend) {
            d = mend;
        }
        if (now.day == d && now.hour == h && last_k != now_k) {
            if (i == 0u) {
                nd_mbase_first_MbillDay_flag(m) = 0x5Au;
            }
            freeze_emit(instance, ND_FREEZE_BILL, 0u, LastBillingTime,
                        &now, NULL);
            last_k = now_k;
        }
    }
}

__attribute__((noinline))
int freeze_pro(void *instance, void *task, void *mesg)
{
    (void)task;
    (void)mesg;
    struct mbase_control_block_t *m = MBASE_OF(instance);
    struct tm *time = &((stategrid_context_t *)instance)->time;

    (void)record_rollback_after_set_time(instance, 0x5Au);
    if (time->tm_sec == 0) {
        freeze_on_minute(instance, m, time);
    }

    uint16_t dly = nd_mbase_trigger_insfreeze_delay_sec(m);
    if (dly != 0xFFFFu) {
        if (dly > 0u) {
            dly--;
        }
        if (dly == 0u) {
            nd_mbase_trigger_insfreeze_delay_sec(m) = 0xFFFFu;
            freeze_emit(instance, ND_FREEZE_INSTANT, 0u, 0u, NULL, time);
        } else {
            nd_mbase_trigger_insfreeze_delay_sec(m) = dly;
        }
    }
    return 1;
}

static __attribute__((noinline)) void create_freeze_at(
    void *instance, uint8_t kind, uint16_t last_id,
    const nd_datetime_t *when, uint8_t set_flag)
{
    struct tm record_tm;

    sg_dt_to_tm(when, &record_tm);
    if (set_flag) {
        nd_mbase_first_MbillDay_flag(MBASE_OF(instance)) = 0x5Au;
    }
    freeze_emit(instance, kind, 0u, last_id, when, &record_tm);
    nd_platform_watchdog_kick(instance);
}

static uint32_t dt_total_day(const nd_datetime_t *d)
{
    return nd_calendar_total_day(d->day, d->month, d->year);
}

__attribute__((noinline))
int freeze_power_on_pro(void *instance, void *task, void *mesg)
{
    (void)task;
    (void)mesg;
    struct mbase_control_block_t *m = MBASE_OF(instance);
    uint32_t zero = 0u;

    nd_mbase_trigger_insfreeze_delay_sec(m) = 0xFFFFu;
    (void)record_rollback_after_set_time(instance, 0x5Au);

    if (((stategrid_context_t *)instance)->reset_flag == 0x5Au) {
        uint32_t *seq = nd_mbase_minute_freeze_seq(m);
        for (uint8_t i = 0u; i < 8u; i++) {
            uint32_t stored = 0u;
            if (sg_freeze_last_sequence(instance, i, &stored) == 0
                && stored != 0xFFFFFFFFu && seq[i] < stored + 1u) {
                seq[i] = stored + 1u;
            }
        }
    }

    const struct tm *pd_tm = &nd_mbase_v_powerdown_tm(m);
    struct tm tm_out;
    if (!rtc_tm_valid(pd_tm)) {
        uint32_t stored = 0u;
        pd_tm = &nd_mbase_powerdown_tm(m);
        if (sg_param_read(instance, PDTime_Frez, &stored, 4u) >= 0
            && stored != 0u) {
            rtc_localtime(stored, &tm_out);
            if (rtc_tm_valid(&tm_out)) {
                pd_tm = &tm_out;
            }
        }
    }

    uint8_t tmp[3];
    (void)sg_param_read(instance, DayFreeze_period, tmp, 3u);
    uint16_t period = buf_to_uint16_msb(&tmp[1]);
    if (period == 0u) {
        period = 1u;
    }

    if (rtc_tm_valid(pd_tm)) {
        nd_datetime_t pd_dt, now_dt, last_dt;
        sg_tm_to_dt(pd_tm, &pd_dt);
        sg_tm_to_dt(&((stategrid_context_t *)instance)->time, &now_dt);

        /* Day backfill */
        sg_read_dt(instance, LastDayFreezTime, &last_dt);
        uint32_t now_d = dt_total_day(&now_dt);
        uint32_t pd_d = dt_total_day(&pd_dt);
        uint32_t last_d = dt_total_day(&last_dt);
        if (now_d > pd_d) {
            uint32_t periods = (now_d - pd_d) / period;
            uint32_t step = periods > ND_FREEZE_DAY_CATCH_UP_MAX
                                ? periods - ND_FREEZE_DAY_CATCH_UP_MAX + 1u
                                : 1u;
            for (; step <= periods; step++) {
                uint32_t pt = pd_d + step * period;
                if (pt > last_d) {
                    nd_datetime_t when;
                    last_d = pt;
                    nd_calendar_from_total_day(pt, &when);
                    create_freeze_at(instance, ND_FREEZE_DAY,
                                     LastDayFreezTime, &when, 0u);
                }
            }
        }

        /* Bill-day backfill */
        nd_freeze_bill_date_t bill[ND_FREEZE_BILL_DATES];
        sg_read_dt(instance, LastBillingTime, &last_dt);
        (void)sg_param_read(instance, Balance_Time, bill, 6u);
        uint32_t now_k = sg_dt_key(&now_dt);
        uint32_t pd_k = sg_dt_key(&pd_dt);
        uint32_t last_k = sg_dt_key(&last_dt);
        uint8_t cur_mon = pd_dt.month;
        uint16_t cur_yr = pd_dt.year;
        for (uint8_t mo = 0u; mo < ND_FREEZE_BILL_CATCH_UP_MONTHS; mo++) {
            uint8_t mend = nd_calendar_days_in_month(cur_mon, cur_yr);
            uint16_t keys[ND_FREEZE_BILL_DATES];
            uint8_t n_valid = 0u;
            for (uint8_t i = 0u; i < ND_FREEZE_BILL_DATES; i++) {
                uint8_t d = bill[i].day, h = bill[i].hour;
                if (d == 0u || d > 31u || h > 23u) {
                    continue;
                }
                if (d > mend) {
                    d = mend;
                }
                keys[n_valid++] = (uint16_t)(((uint16_t)d << 7) | ((uint16_t)h << 2) | i);
            }
            for (uint8_t a = 0u; a < n_valid; a++) {
                for (uint8_t b = (uint8_t)(a + 1u); b < n_valid; b++) {
                    if (keys[b] < keys[a]) {
                        uint16_t tmp_k = keys[a];
                        keys[a] = keys[b];
                        keys[b] = tmp_k;
                    }
                }
            }
            for (uint8_t p = 0u; p < n_valid; p++) {
                uint16_t k = keys[p];
                nd_datetime_t cand = {
                    0u, 0u, (uint8_t)((k >> 2) & 31u),
                    (uint8_t)(k >> 7), cur_mon, cur_yr,
                };
                uint32_t ck = sg_dt_key(&cand);
                if (ck > now_k) {
                    mo = ND_FREEZE_BILL_CATCH_UP_MONTHS;
                    break;
                }
                if (ck > last_k && ck >= pd_k) {
                    create_freeze_at(instance, ND_FREEZE_BILL,
                                     LastBillingTime, &cand, (k & 3u) == 0u);
                    last_k = ck;
                }
            }
            if (++cur_mon > 12u) {
                cur_mon = 1u;
                cur_yr++;
            }
        }
    }

    nd_mbase_frz_replenish_end(m) = 0x5Au;
    (void)sg_param_write(instance, PDTime_Frez, &zero, 4u);
    memset(&nd_mbase_v_powerdown_tm(m), 0, sizeof(nd_mbase_v_powerdown_tm(m)));
    return 1;
}

/* -------------------------------------------------------------------------
 * Unified 698/645 record selection, projection & record_storage port
 * (folded from retired app/protocol/dl698_record_port.c)
 * ------------------------------------------------------------------------- */

#define ND_RECORD_645_EMPTY 300
#define ND_RECORD_MAX_UNIT_SIZE 2048u

uint8_t check_capture_exist(uint32_t rcsd_req, uint32_t rcsd_src)
{
    if (rcsd_req == rcsd_src) {
        return true;
    }
    uint16_t oi = (uint16_t)(rcsd_req >> 16);
    uint8_t idx_req = (uint8_t)rcsd_req;
    uint8_t idx_src = (uint8_t)rcsd_src;
    if (oi != (uint16_t)(rcsd_src >> 16)
        || (((rcsd_req ^ rcsd_src) >> 13) & 0x07u) != 0u
        || (idx_src != 0u && idx_req != idx_src)) {
        return false;
    }
    uint8_t attr_req = (uint8_t)((rcsd_req >> 8) & 0x1Fu);
    uint8_t attr_src = (uint8_t)((rcsd_src >> 8) & 0x1Fu);
    uint8_t type = (uint8_t)(rcsd_req >> 28);
    if (type == 0u) {
        return idx_req <= 13u
               && (attr_req == 2u || attr_req == 4u)
               && (attr_src == 2u || attr_src == 4u);
    }
    if (type == 2u && attr_req == 2u && attr_src == 2u
        && ((oi >= 0x2000u && oi <= 0x2006u) || oi == 0x200Au)) {
        return idx_req <= ((oi <= 0x2003u) ? 1u : 2u);
    }
    return false;
}

typedef struct {
    void *instance;
    uint8_t *src;
    const uint32_t *req;
    const uint32_t *rsrc;
    const uint16_t *caplen;
    uint8_t req_n;
    uint8_t d645;
    uint8_t schem;
} rec_pkg_t;

static int rec_fmt(const rec_pkg_t *a, uint8_t *des, uint8_t *src,
                   uint32_t req, uint32_t rsrc,
                   enum format_conversion_mode mode)
{
    return a->d645
               ? record_change_format_645(a->instance, des, src, req, rsrc,
                                          mode)
               : record_change_format(a->instance, des, src, req, rsrc, mode);
}

static int rec_col_len(const rec_pkg_t *a, uint8_t *src, uint32_t req)
{
    uint8_t *tmp = ((stategrid_context_t *)a->instance)->work.work.record.capture_value;
    int len = rec_fmt(a, tmp, src, req, 0u, RFC_GET_STORE_LEN);
    return len < 0 ? nd_size(a->instance, tmp, req) : len;
}

static __attribute__((noinline)) int record_data_package_01(
    const rec_pkg_t *a, uint8_t *des, uint8_t mode)
{
    uint8_t *p_des = des;
    uint8_t *tmpbuf =
        ((stategrid_context_t *)a->instance)->work.work.record.capture_value;
    uint8_t d645 = a->d645;
    uint32_t src_count = a->rsrc[0];
    uint32_t schem_mask = (uint32_t)a->schem << 13;

    for (uint8_t i = 0u; i < a->req_n; i++) {
        uint8_t *p_src = a->src;
        uint32_t req_oad = a->req[i];
        if (schem_mask != 0u) {
            uint16_t oi = (uint16_t)(req_oad >> 16);
            if (oi == 0x2021u || oi == 0x2023u) {
                req_oad |= schem_mask;
            }
        }
        uint32_t k;
        for (k = 1u; k <= src_count; k++) {
            if (check_capture_exist(req_oad, a->rsrc[k])) {
                int slen = rec_col_len(a, p_src, req_oad);
                if (slen > 0) {
                    int n = 0;
                    while (n < slen && p_src[n] == 0xFFu) {
                        n++;
                    }
                    if (n >= slen) {
                        uint16_t flen = d645 ? (a->caplen ? a->caplen[i + 1u] : 0u) : 1u;
                        if (mode) {
                            memset(p_des, d645 ? 0xFF : 0, flen);
                        }
                        p_des += flen;
                    } else {
                        const uint8_t *srcbuf = tmpbuf;
                        int olen = rec_fmt(a, tmpbuf, p_src, req_oad,
                                           a->rsrc[k], RFC_READ);
                        if (olen < 0) {
                            olen = slen;
                            srcbuf = p_src;
                        }
                        if (mode) {
                            memcpy(p_des, srcbuf, (size_t)olen);
                        }
                        p_des += olen;
                    }
                } else {
                    if (mode) {
                        *p_des = 0u;
                    }
                    p_des++;
                }
                break;
            }
            int skip = rec_col_len(a, p_src, a->rsrc[k]);
            p_src += (skip > 0) ? skip : 1;
        }
        if (k > src_count) {
            int olen = 1;
            if (d645) {
                olen = rec_fmt(a, tmpbuf, p_src, req_oad, 0u,
                               RFC_GET_ORIGINAL_LEN);
                if (olen < 0) {
                    olen = a->caplen ? (int)a->caplen[i + 1u] : 0;
                }
            }
            if (mode) {
                memset(p_des, d645 ? 0xFF : 0, (size_t)olen);
            }
            p_des += olen;
        }
    }
    return (int)(p_des - des);
}

int nd_record_package_01_dialect(void *instance, uint8_t *des, uint8_t *src,
                                 uint32_t *req, uint32_t *rsrc,
                                 uint16_t *caplen, uint8_t mode, uint8_t dialect)
{
    rec_pkg_t a = {
        instance, src, &req[1], rsrc, caplen, (uint8_t)req[0], dialect, 0u
    };
    return record_data_package_01(&a, des, mode);
}

static int record_empty_result(uint8_t *buf, uint8_t d645)
{
    if (d645) {
        return -ND_RECORD_645_EMPTY;
    }
    buf[0] = 0u;
    return 1;
}

/* caplen != NULL selects the 645 wire dialect; NULL selects 698 A-XDR. */
#ifdef __arm__
#define REC_STORAGE(c) ((c)->instance)
#define REC_RES(c)     ((c)->instance)
#define REC_PLAT(c)    ((c)->instance)
#else
#define REC_STORAGE(c) ((c)->record_storage)
#define REC_RES(c)     ((c)->resource)
#define REC_PLAT(c)    ((c)->platform)
#endif

static __attribute__((noinline)) int record_data_package(
    nd_dl698_record_ctx_t *ctx, const nd_dl698_record_req_t *req,
    const uint16_t *caplen)
{
    uint8_t d645 = (uint8_t)(caplen != NULL);
    uint8_t *buf = req->out;
    uint16_t buf_size = req->capacity;
    uint32_t save_idx = 0u;
    struct circular_info_t ci;
    uint32_t *rcsd_src =
        ((stategrid_context_t *)ctx->instance)->work.work.record.captures;
    uint16_t len = 0u, prev_len = 0u, number = 0u;
    uint8_t schem = 0u;
    uint32_t interval = req->interval;
    uint8_t *p = d645 ? buf : buf + 3;
    uint16_t oi = (uint16_t)(req->oad >> 16);

    if (!d645) {
        if (check_record_table_oad__support(ctx->instance, req->oad) < 0) {
            return -ND_DL698_RECORD_DAR_OBJECT_NOT_EXIST;
        }
        if (oi == 0x3005u && (uint8_t)((req->oad >> 8) & 0x1Fu) != 7u) {
            return record_empty_result(buf, 0u);
        }
        if (oi == 0x5002u && req->rcsd_n != 0u) {
            uint8_t idx = 0u;
            for (uint8_t i = 1u; i < req->rcsd_n; i++) {
                uint16_t coi = (uint16_t)(req->rcsd[i] >> 16);
                if (coi != 0x2021u && coi != 0x2023u) {
                    idx = i;
                    break;
                }
            }
            schem = (uint8_t)((req->rcsd[idx] >> 13) & 0x07u);
        }
    }
    uint32_t oad_schem = req->oad | ((uint32_t)schem << 13);
    if (nd_record_storage_save_index(REC_STORAGE(ctx), oad_schem,
                                     &save_idx) < 0) {
        return -ND_DL698_RECORD_DAR_OBJECT_NOT_EXIST;
    }

    uint8_t non_period = (uint8_t)(oi < 0x5001u || oi > 0x5007u || oi == 0x5005u);
    memset(&ci, 0, sizeof(ci));
    ci.start_mark = req->start_mark;
    ci.end_mark = req->end_mark;
    ci.mode = req->mode;

    if (req->selector == 1u || req->selector == 2u || req->selector == 9u) {
        int timed = (req->mode == 2u || req->mode == 3u);
        if (req->selector != 9u && non_period && timed) {
            interval = 0u;
            ci.mode = 0u;
        }
        (void)nd_log_output_port(REC_RES(ctx), save_idx, ctx->apdu_cache,
                                 1u, &ci);
        if (req->selector != 9u) {
            ci.mode = req->mode;
            if (!non_period && req->selector == 1u && timed && ci.valid_num > 1u) {
                ci.valid_num = 1u;
            }
        } else {
            if (req->last_no == 0u) {
                return d645 ? -ND_RECORD_645_EMPTY
                            : -ND_DL698_RECORD_DAR_BUFFER_OVERFLOW;
            }
            if (req->last_no > ci.valid_num) {
                return record_empty_result(buf, d645);
            }
            ci.curr_num = (uint16_t)(ci.valid_num - req->last_no);
            ci.valid_num = (uint16_t)(ci.curr_num + 1u);
        }
    }

    if (ci.unit_size > (d645 ? (uint16_t)(cache_max - 500u)
                             : (uint16_t)ND_RECORD_MAX_UNIT_SIZE)
        || ci.valid_num == 0u) {
        return record_empty_result(buf, d645);
    }

    get_capture_list(ctx->instance, oad_schem, rcsd_src, 3u);
    if (req->interval_special != 0u) {
        interval = req->interval_special;
    }
    rec_pkg_t call = {
        ctx->instance, ctx->apdu_cache, req->rcsd, rcsd_src, caplen,
        req->rcsd_n, d645, schem
    };
    uint16_t read_num = ci.valid_num;
    for (uint16_t i = ci.curr_num; i < read_num; i++) {
        nd_platform_watchdog_kick(REC_PLAT(ctx));
        if (nd_log_output_port(REC_RES(ctx), save_idx, ctx->apdu_cache,
                               ci.unit_size, &ci) < 0) {
            return -ND_DL698_RECORD_DAR_OTHERS_ERROR;
        }
        int emit = 0;
        if (interval > 0u) {
            uint8_t *src = ctx->apdu_cache;
            uint32_t value = 0xFFFFFFFFu;
            if ((req->mode == 2u && ci.unit_size >= 10u)
                || (req->mode == 3u && ci.unit_size >= 15u)) {
                uint8_t *tp = src + (req->mode == 2u ? 5u
                                                     : (src[11] == 0xFFu ? 6u : 10u));
                if (*tp == 0x1Cu && req->interval_special == 0u) {
                    value = buf_to_uint32_msb(tp + 1);
                }
            } else if (req->mode == 1u && *src == 0x06u) {
                value = buf_to_uint32_msb(src + 1);
            }
            if (number == 0u) {
                ci.start_mark = value;
            }
            if (value >= ci.start_mark) {
                uint32_t rem = (value - ci.start_mark) % interval;
                ci.start_mark = value + (interval - rem);
                if (rem == 0u) {
                    emit = 1;
                }
            }
        } else {
            uint8_t chk = 2u;
            if (non_period && ((req->mode == 2u && ci.unit_size >= 10u)
                               || (req->mode == 3u && ci.unit_size >= 15u))) {
                uint32_t cur = buf_to_uint32_msb(
                    ctx->apdu_cache + (req->mode == 2u ? 6u : 11u));
                chk = (req->selector == 1u && cur == req->start_mark
                       && cur == req->end_mark)
                          ? 1u
                          : ((req->selector == 2u && cur >= req->start_mark
                              && cur <= req->end_mark)
                                 ? 2u
                                 : 0u);
            }
            if (chk > 0u) {
                if (chk == 1u && number >= 1u) {
                    len = (uint16_t)(len - prev_len);
                    number = 0u;
                }
                emit = 1;
            }
        }
        if (emit) {
            uint16_t one_len = (uint16_t)record_data_package_01(&call, p + len, 0u);
            if ((uint32_t)(p - buf) + len + one_len > buf_size) {
                break;
            }
            one_len = (uint16_t)record_data_package_01(&call, p + len, 1u);
            len = (uint16_t)(len + one_len);
            prev_len = one_len;
            number++;
        }
    }

    if (d645) {
        return (int)len;
    }
    uint8_t count = axdr_len_encode(buf, number);
    if ((uint32_t)(p - buf) + len + count > buf_size) {
        return -ND_DL698_RECORD_DAR_BUFFER_OVERFLOW;
    }
    if (count < 3u) {
        ndv_move_buffer(p, buf + count, len);
    }
    return (int)(len + count);
}

int nd_record_645_package(void *instance, uint8_t *scratch, uint32_t oad,
                          uint16_t last_no, const uint32_t *columns,
                          uint8_t rcsd_n, const uint16_t *caplen, uint8_t *out)
{
    if (rcsd_n > 50u) {
        return -ND_DL698_RECORD_DAR_BUFFER_OVERFLOW;
    }
    nd_dl698_record_ctx_t ctx = {
        .instance = instance,
        .apdu_cache = scratch,
#ifndef __arm__
        .record_storage = instance,
        .resource = instance,
        .platform = instance,
#endif
    };
    nd_dl698_record_req_t req = {
        oad, 9u, 0u, last_no, 0u, 0xFFFFFFFFu, 0u, 0u, columns, rcsd_n, out,
        (uint16_t)(cache_max - 500u)
    };
    return record_data_package(&ctx, &req, caplen);
}

static int record_port_finish(int ret, nd_dl698_record_rsp_t *rsp)
{
    if (ret < 0) {
        rsp->dar = (int16_t)-ret;
        return -1;
    }
    rsp->length = (uint16_t)ret;
    return 0;
}

static __attribute__((noinline)) int record_port_read_default(
    nd_dl698_record_ctx_t *binding, const nd_dl698_record_req_t *req)
{
    uint32_t *rcsd_req = ((stategrid_context_t *)binding->instance)->work.work.record.captures;
    nd_dl698_record_req_t r = *req;

    rcsd_req[0] = 0u;
    (void)get_capture_list(binding->instance, req->oad, rcsd_req, 3u);
    if (rcsd_req[0] > ND_DL698_RECORD_MAX_RCSD) {
        return -ND_DL698_RECORD_DAR_BUFFER_OVERFLOW;
    }
    r.rcsd = &rcsd_req[1];
    r.rcsd_n = (uint8_t)rcsd_req[0];
    return record_data_package(binding, &r, NULL);
}

int dl698_record_port_read_one(void *ctx, const nd_dl698_record_req_t *req,
                               nd_dl698_record_rsp_t *rsp)
{
    rsp->length = 0u;
    rsp->dar = 0;
    if (req->rcsd_n != 1u || req->rcsd == NULL) {
        rsp->dar = ND_DL698_RECORD_DAR_BUFFER_OVERFLOW;
        return -1;
    }
    return record_port_finish(
        record_data_package((nd_dl698_record_ctx_t *)ctx, req, NULL), rsp);
}

static int record_port_read(void *ctx, const nd_dl698_record_req_t *req,
                            nd_dl698_record_rsp_t *rsp)
{
    nd_dl698_record_ctx_t *binding = (nd_dl698_record_ctx_t *)ctx;

    rsp->length = 0u;
    rsp->dar = 0;
    if (req->rcsd_n > ND_DL698_RECORD_MAX_RCSD
        || (req->rcsd_n > 0u && req->rcsd == NULL)) {
        rsp->dar = ND_DL698_RECORD_DAR_BUFFER_OVERFLOW;
        return -1;
    }
    int ret = (req->rcsd_n == 0u)
                  ? record_port_read_default(binding, req)
                  : record_data_package(binding, req, NULL);
    if ((req->oad & 0xF0000000u) == 0x30000000u
        && ret != -ND_DL698_RECORD_DAR_OBJECT_NOT_EXIST
        && !((uint16_t)(req->oad >> 16) == 0x3005u
             && (uint8_t)((req->oad >> 8) & 0x1Fu) != 7u)) {
        (void)stategrid_report_3320_list_confirmed(binding->instance,
                                                   binding->channel,
                                                   req->oad, 0u);
    }
    return record_port_finish(ret, rsp);
}

static int record_port_captures(void *ctx, uint32_t oad, uint32_t *list,
                                uint16_t capacity)
{
    nd_dl698_record_ctx_t *binding = (nd_dl698_record_ctx_t *)ctx;
    uint32_t *captures = ((stategrid_context_t *)binding->instance)->work.work.record.captures;

    if (list == NULL || capacity == 0u) {
        return -1;
    }
    captures[0] = 0u;
    (void)get_capture_list(binding->instance, oad, captures, 3u);
    if (captures[0] > ND_DL698_RECORD_MAX_RCSD || captures[0] > capacity) {
        return -1;
    }
    memcpy(list, &captures[1], (size_t)captures[0] * sizeof(list[0]));
    return (int)captures[0];
}

static const nd_dl698_record_port_t record_port = {
    .read = record_port_read,
    .captures = record_port_captures,
};

const nd_dl698_record_port_t *dl698_record_port(void)
{
    return &record_port;
}

__attribute__((noinline))
int nd_record_storage_save_index(void *ctx, uint32_t oad, uint32_t *index)
{
    nd_obj_record_addr_t addr;

    if (ctx == NULL || index == NULL || !nd_mb_valid(ctx)
        || nd_obj_record_resolve(oad, &addr) < 0) {
        return -1;
    }
    *index = addr.save;
    return 0;
}

int nd_record_storage_change_format(void *ctx, uint8_t *des,
                                    const uint8_t *src, uint32_t oad_req,
                                    uint32_t oad_src, int mode)
{
    if (ctx == NULL) {
        return -1;
    }
    return record_change_format(ctx, des, (uint8_t *)(uintptr_t)src,
                                oad_req, oad_src,
                                (enum format_conversion_mode)mode);
}

int nd_record_storage_clear_program_list(void *ctx, void *pipeline, void *mesg)
{
    (void)pipeline;
    (void)mesg;
    return ctx == NULL ? -1 : program_list_clear(ctx, 0u);
}

int nd_record_storage_trigger_645_record(void *ctx, uint32_t di, uint8_t tag)
{
    return ctx == NULL ? -1 : trigger_MeterWr645_record(ctx, di, tag);
}

/* Link-time seams for zero-vtable record dispatch. */
int nd698_link_record_read(void *ctx, const nd_dl698_record_req_t *req,
                           nd_dl698_record_rsp_t *rsp)
{ return record_port_read(ctx, req, rsp); }

int nd698_link_record_captures(void *ctx, uint32_t oad, uint32_t *list,
                               uint8_t capacity)
{ return record_port_captures(ctx, oad, list, capacity); }
