#include "components/profiles/stategrid_single/include/event_data_port.h"

#include <string.h>

#include "components/profiles/stategrid_single/include/dl698_report_port.h"
#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"
#include "components/protocol/dl698/nd698_types.h"
#include "targets/metering/stategrid_single/protocol698/event_oad_view.h"
#include "targets/metering/stategrid_single/protocol698/record_capture_view.h"
#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "domains/telemetry/events/event_id.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "targets/metering/stategrid_single/tools/app_resource_tool/resource_tool.h"

#define MBASE_OF(ctx) (((stategrid_context_t *)(ctx))->mbase)
#define PERSISTENT_OFF(offset) \
    ((uint16_t)((uint32_t)(offset) - nd_mbase_offset_persistent_section_start()))

uint32_t sg_event_seq_read(void *instance, uint32_t sequence_index);
void sg_event_seq_write(void *instance, uint32_t sequence_index, uint32_t sequence,
                        int persist_minute);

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


static __attribute__((noinline)) void active_cmd_update(
    struct mbase_control_block_t *m, uint16_t set, uint16_t clear)
{
    nd_mbase_active_report_CMDtype(m) =
        (uint16_t)((nd_mbase_active_report_CMDtype(m) | set) & ~clear);
}

static uint8_t event_capture_kind(uint16_t record_id)
{
    switch (record_id) {
    case MeterWrS: return 0x11;
    case MeterWrR: return 0x32;
    case SetTimeS:
    case BroadcastTimeS: return 0x50;
    case MeterWr645S: return 0x21;
    case MeterWr645R: return 0x42;
    default: return 0x02;
    }
}

static __attribute__((noinline)) void sg_event_datetime_payload(
    uint32_t oad, const struct tm *when, int round_minute, uint8_t *out)
{
    uint8_t tmp[7];
    uint32_to_buf_msb(oad, &out[0]);
    out[4] = 8;
    out[5] = 0x1C;
    rtc_format_change_from_tm((struct tm *)when, tmp);
    if (round_minute) {
        tmp[0] = 0;
    }
    mem_swap_cpy(&out[6], &tmp[0], 7);
}

static int event_lookup_info(void *ctx, uint16_t record_id,
                             nd_event_catalog_entry_t *entry,
                             struct record_storage_id_info_t *info)
{
    if (!nd_event_catalog_lookup(record_id, entry)) {
        return -1;
    }
    return get_record_id_info(ctx, entry->oad, info);
}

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

int nd_event_record_slot(void *ctx, uint16_t record_id,
                             uint32_t *save_index)
{
    nd_event_catalog_entry_t entry;
    struct record_storage_id_info_t info;

    if (event_lookup_info(ctx, record_id, &entry, &info) <= 0) {
        return -1;
    }
    *save_index = info.save_index;
    return 0;
}

/* Small-capacity callers get a scratch list because get_capture_list writes
 * up to 50 keys regardless of the destination. The record pass passes the
 * full work-area list, so LTO drops this cold branch and its 204 B frame from
 * the event-record path. */
static __attribute__((noinline)) int capture_list_narrow(void *ctx, uint32_t oad,
                                                         uint32_t *list,
                                                         uint8_t capacity)
{
    uint32_t capture[50 + 1];
    uint8_t count;

    capture[0] = 0;
    (void)get_capture_list(ctx, oad, capture, 3);
    count = (uint8_t)capture[0];
    if (count > (uint8_t)(capacity - 1)) {
        count = (uint8_t)(capacity - 1);
    }
    list[0] = count;
    memcpy(&list[1], &capture[1], (size_t)count * sizeof(uint32_t));
    return 0;
}

int nd_event_capture_list(void *ctx, uint16_t record_id, uint32_t *list,
                              uint8_t capacity)
{
    nd_event_catalog_entry_t entry;

    if (capacity == 0) {
        return -1;
    }
    if (!nd_event_catalog_lookup(record_id, &entry)) {
        return -1;
    }
    if (capacity <= 50u) {
        return capture_list_narrow(ctx, entry.oad, list, capacity);
    }
    list[0] = 0;
    (void)get_capture_list(ctx, entry.oad, list, 3);
    if (list[0] > (uint32_t)(capacity - 1)) {
        list[0] = (uint32_t)(capacity - 1);
    }
    return 0;
}

int nd_event_capture_value(void *ctx, uint16_t record_id,
                               uint32_t capture_key, uint8_t mode,
                               const uint8_t *payload, uint8_t *out,
                               uint16_t capacity)
{
    stategrid_context_t *sg = ctx;
    int16_t single_len = 0;
    int ret;

    if (sg == NULL) {
        return -1;
    }
    uint8_t *tmpbuf = sg->work.work.record.capture_value;
    if (capacity > STG_EVENT_CAPTURE_VALUE_MAX) {
        capacity = STG_EVENT_CAPTURE_VALUE_MAX;
    }
    uint8_t km = event_capture_kind(record_id);
    nd_record_capture_kind_t capture_kind =
        (nd_record_capture_kind_t)(km & 0x0fu);
    nd_record_kind_t scheme_kind = (nd_record_kind_t)(km >> 4);
    uint32_t obj = nd_record_capture_oad(
        capture_kind, capture_key,
        nd_mbase_MeterWr_SetTime_flag(MBASE_OF(ctx)) == 0x5A);
    uint8_t scheme_valid = nd_record_capture_visible(mode, obj, scheme_kind);
    uint8_t wr_flag = (uint8_t)((mode != ND_EVENT_MODE_END) || scheme_valid);
    uint8_t *des;
    uint8_t *src;
    enum format_conversion_mode fmt;

    if (scheme_valid) {
        if (payload != NULL &&
            obj == buf_to_uint32_msb((uint8_t *)&payload[0])) {
            single_len = (int16_t)payload[4];
            if (single_len > (int16_t)STG_EVENT_CAPTURE_VALUE_MAX) {
                single_len = 0;
            } else {
                ndv_memcopy(tmpbuf, (uint8_t *)&payload[5], single_len);
            }
        }
        if (single_len == 0) {
            single_len = nd_sg698_read_oad(ctx, obj, tmpbuf, capacity);
        }
        des = out;
        src = tmpbuf;
        fmt = RFC_WRITE;
    } else {
        single_len = nd_size(ctx, tmpbuf, obj);
        des = tmpbuf;
        src = out;
        fmt = RFC_GET_STORE_LEN;
    }
    if (single_len > 0 &&
        (!scheme_valid || single_len < (int16_t)STG_EVENT_CAPTURE_VALUE_MAX)) {
        ret = record_change_format(ctx, des, src, obj, 0, fmt);
        if (ret >= 0) {
            single_len = (int16_t)ret;
        } else if (scheme_valid) {
            memcpy(out, tmpbuf, single_len);
        }
    }
    if (single_len > 0) {
        if (!scheme_valid && wr_flag) {
            memset(out, 0xFF, single_len);
        }
        return single_len;
    }
    if (scheme_valid || wr_flag) {
        out[0] = 0;
    }
    return 1;
}

int nd_event_sequence_next(void *ctx, uint16_t record_id, uint8_t *out)
{
    nd_event_catalog_entry_t entry;
    struct record_storage_id_info_t info;

    if (event_lookup_info(ctx, record_id, &entry, &info) <= 0) {
        return -1;
    }
    uint32_t sequence = sg_event_seq_read(ctx, info.sequence_index);
    mem_swap_cpy(out, (uint8_t *)&sequence, 4);
    sg_event_seq_write(ctx, info.sequence_index, sequence + 1u, 0);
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
    uint16_t s_index = (uint16_t)(nd_mbase_offset_power_on_sec_accum()
                       - nd_mbase_offset_persistent_section_start());
    if (PowerOffS == record_id) {
        if ((((stategrid_context_t *)ctx)->ac_power_status == ND_WIRE_POWER_ON)
            && (nd_mbase_power_on_sec_accum(m)
                >= nd_mbase_active_report_sec_limit(m))) {
            active_cmd_update(m, ACTIVE_REPORT_3011_START,
                              ACTIVE_REPORT_3011_END);
            dl698_report_retry_clear(ctx, R_3011_START);
            sg_ee_region_io(ctx, SG_EE_PERSIST, s_index,
                            (uint8_t *)&nd_mbase_power_on_sec_accum(m), 4, 1);
        }
    } else if (PowerOffE == record_id) {
        uint32_t last_poweron_time = 0;
        sg_ee_region_io(ctx, SG_EE_PERSIST, s_index, (uint8_t *)&last_poweron_time, 4, 0);
        int expired = last_poweron_time >= nd_mbase_active_report_sec_limit(m);
        active_cmd_update(m, expired ? ACTIVE_REPORT_3011_END : 0,
                          ACTIVE_REPORT_3011_START);
        if (expired) {
            dl698_report_retry_clear(ctx, R_3011_END);
        }
        last_poweron_time = 0;
        sg_ee_region_io(ctx, SG_EE_PERSIST, s_index, (uint8_t *)&last_poweron_time, 4, 1);
    }
    return 0;
}

int nd_event_report_commit_post(void *ctx, uint16_t record_id)
{
    stategrid_context_t *sg = ctx;
    uint8_t next;

    if (sg == NULL) {
        return -1;
    }
    uint8_t *ht = &sg->work.commit_head;
    next = (uint8_t)((ht[0] + 1u) % STG_REPORT_COMMIT_QUEUE);
    if (next == ht[1]) {
        /* Full: the oldest pending id makes room, matching the legacy event
         * FIFO's overwrite-on-full policy. */
        ht[1] = (uint8_t)((ht[1] + 1u) % STG_REPORT_COMMIT_QUEUE);
    }
    sg->work.commit_id[ht[0]] = record_id;
    ht[0] = next;
    return 1;
}

/* Called once per main-loop pass; out of line so the commit locals stay off
 * the loop frame. */
int __attribute__((noinline)) nd_event_report_commit_step(void *ctx)
{
    stategrid_context_t *sg = ctx;
    uint16_t record_id;

    if (sg == NULL) {
        return 0;
    }
    uint8_t *ht = &sg->work.commit_head;
    if (ht[1] == ht[0]) {
        return 0;
    }
    record_id = sg->work.commit_id[ht[1]];
    ht[1] = (uint8_t)((ht[1] + 1u) % STG_REPORT_COMMIT_QUEUE);
    return nd_event_report_committed(ctx, record_id);
}


int nd_event_record_id_from_oad(void *ctx, uint32_t oad, uint16_t *record_id)
{
    uint16_t id;
    nd_event_catalog_entry_t entry;

    (void)ctx;
    for (id = 0; id < RECORD_ID_END; id++) {
        if (!nd_event_catalog_lookup(id, &entry)) {
            continue;
        }
        if (((entry.oad ^ oad) & 0xFFFFE000u) != 0) {
            continue;
        }
        *record_id = id;
        return 0;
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

    for (uint8_t i = 0; i < 4; i++) {
        state[i] &= ~bit;
        report_stat_reset_from_698(ctx, bit);
    }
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
    if (out == NULL || when == NULL || capacity < 13) {
        return -1;
    }
    sg_event_datetime_payload(0x20200200, when, 0, out);
    return 13;
}

int nd_event_active_report_clear(void *ctx)
{
    active_cmd_update(MBASE_OF(ctx), 0,
                      ACTIVE_REPORT_3011_END | ACTIVE_REPORT_3011_START);
    return 0;
}
