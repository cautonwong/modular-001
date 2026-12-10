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

    if (!nd_event_catalog_lookup(record_id, &entry)) {
        return -1;
    }
    if (get_record_id_info(ctx, entry.oad, &info) <= 0) {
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
    uint32_t capture[50 + 1] = {0};
    uint8_t count;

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

/* Moved from gs_record.c: record-time capture rewrite. */
static uint32_t event_capture_change(void *ctx, uint32_t obj,
                                     uint16_t record_id)
{
    nd_record_capture_kind_t kind = ND_RECORD_CAPTURE_DEFAULT;

    switch (record_id) {
    case BroadcastTimeS:
    case SetTimeS:
        kind = ND_RECORD_CAPTURE_SET_TIME;
        break;
    case MeterWr645S:
    case MeterWrS:
        kind = ND_RECORD_CAPTURE_PROGRAM;
        break;
    default:
        break;
    }
    return nd_record_capture_oad(kind, obj,
                                 nd_mbase_MeterWr_SetTime_flag(nd_mb_mbase(ctx)) == 0x5A);
}

/* Moved from gs_record.c: scheme and attribute visibility. */
static uint8_t event_check_scheme(uint8_t mode, uint32_t obj,
                                  uint16_t record_id)
{
    nd_record_kind_t kind = ND_RECORD_KIND_DEFAULT;

    switch (record_id) {
    case MeterWrS:
        kind = ND_RECORD_KIND_METER_WR;
        break;
    case MeterWr645S:
        kind = ND_RECORD_KIND_METER_WR_645;
        break;
    case MeterWrR:
        kind = ND_RECORD_KIND_METER_WR_R;
        break;
    case MeterWr645R:
        kind = ND_RECORD_KIND_METER_WR_645_R;
        break;
    case SetTimeS:
    case BroadcastTimeS:
        kind = ND_RECORD_KIND_SET_TIME;
        break;
    default:
        break;
    }
    return nd_record_capture_visible(mode, obj, kind);
}

int nd_event_capture_value(void *ctx, uint16_t record_id,
                               uint32_t capture_key, uint8_t mode,
                               const uint8_t *payload, uint8_t *out,
                               uint16_t capacity)
{
    stategrid_context_t *sg = ctx;
    uint8_t *tmpbuf;
    uint16_t read_capacity;
    int16_t single_len = 0;
    uint32_t obj;
    uint8_t scheme_valid;
    uint8_t scheme_invalid_wr_flag;
    int ret;

    if (sg == NULL) {
        return -1;
    }
    tmpbuf = sg->work.work.record.capture_value;
    read_capacity = capacity;
    if (read_capacity > STG_EVENT_CAPTURE_VALUE_MAX) {
        read_capacity = STG_EVENT_CAPTURE_VALUE_MAX;
    }
    obj = event_capture_change(ctx, capture_key, record_id);
    scheme_valid = event_check_scheme(mode, obj, record_id);
    scheme_invalid_wr_flag = 1;
    if ((mode == ND_EVENT_MODE_END) && (scheme_valid == 0)) {
        scheme_invalid_wr_flag = 0;
    }

    if (scheme_valid) {
        if (payload != NULL) {
            if (obj == buf_to_uint32_msb((uint8_t *)&payload[0])) {
                single_len = (int16_t)payload[4];
                if (single_len > (int16_t)STG_EVENT_CAPTURE_VALUE_MAX) {
                    single_len = 0;
                } else {
                    ndv_memcopy(tmpbuf, (uint8_t *)&payload[5], single_len);
                }
            }
        }
        if (single_len == 0) {
            single_len = nd_sg698_read_oad(ctx, obj, tmpbuf, read_capacity);
        }
        if ((single_len > 0) && (single_len < (int16_t)STG_EVENT_CAPTURE_VALUE_MAX)) {
            ret = record_change_format(ctx, out, tmpbuf, obj, 0, RFC_WRITE);
            if (ret >= 0) {
                single_len = (int16_t)ret;
            } else {
                memcpy(out, tmpbuf, single_len);
            }
        }
        if (single_len > 0) {
            return single_len;
        }
        memset(out, 0, 1);
        return 1;
    }

    single_len = nd_size(ctx, tmpbuf, obj);
    if (single_len > 0) {
        ret = record_change_format(ctx, tmpbuf, out, obj, 0,
                                   RFC_GET_STORE_LEN);
        if (ret >= 0) {
            single_len = (int16_t)ret;
        }
    }
    if (single_len > 0) {
        if (scheme_invalid_wr_flag) {
            memset(out, 0xFF, single_len);
        }
        return single_len;
    }
    if (scheme_invalid_wr_flag) {
        memset(out, 0, 1);
    }
    return 1;
}

int nd_event_sequence_next(void *ctx, uint16_t record_id, uint8_t *out)
{
    void *port =
        stategrid_resource_port((const stategrid_context_t *)ctx);
    nd_event_catalog_entry_t entry;
    struct record_storage_id_info_t info;
    uint32_t sequence = 0;
    uint16_t seq_id;

    if (!nd_event_catalog_lookup(record_id, &entry)) {
        return -1;
    }
    if (get_record_id_info(ctx, entry.oad, &info) <= 0) {
        return -1;
    }
    seq_id = (uint16_t)info.sequence_index;
    if ((seq_id >= MinuteFreeze1_seq) && (seq_id <= MinuteFreeze8_seq)) {
        mem_swap_cpy(out,
                     (uint8_t *)&(nd_mbase_minute_freeze_seq(nd_mb_mbase(ctx)))[seq_id
                                                              - MinuteFreeze1_seq],
                     4);
        (nd_mbase_minute_freeze_seq(nd_mb_mbase(ctx)))[seq_id - MinuteFreeze1_seq]++;
    } else {
        nd_get_index_port(port, info.sequence_index, (uint8_t *)&sequence,
                          sizeof(sequence));
        mem_swap_cpy(out, (uint8_t *)&sequence, 4);
        sequence++;
        nd_set_index_port(port, info.sequence_index, (uint8_t *)&sequence,
                          sizeof(sequence));
    }
    return 0;
}

int nd_event_report_committed(void *ctx, uint16_t record_id)
{
    void *port =
        stategrid_resource_port((const stategrid_context_t *)ctx);
    nd_event_catalog_entry_t entry;
    uint8_t event_scheme;
    uint32_t oad;
    uint32_t s_index, last_poweron_time = 0;

    if (!nd_event_catalog_lookup(record_id, &entry)) {
        return -1;
    }
    oad = entry.oad;

    if (entry.mode == ND_EVENT_MODE_START) {
        event_scheme = 1;
        report_645state_judge(ctx, oad);
    } else {
        event_scheme = 4;
    }
    stategrid_report_3320_list_add(ctx, oad | (event_scheme << 13));
    if (PowerOffS == record_id) {
        if ((((stategrid_context_t *)ctx)->ac_power_status == ND_WIRE_POWER_ON)
            && (nd_mbase_power_on_sec_accum(nd_mb_mbase(ctx))
                >= nd_mbase_active_report_sec_limit(nd_mb_mbase(ctx)))) {
            nd_mbase_active_report_CMDtype(nd_mb_mbase(ctx)) |= ACTIVE_REPORT_3011_START;
            nd_mbase_active_report_CMDtype(nd_mb_mbase(ctx)) &= ~ACTIVE_REPORT_3011_END;
            dl698_report_retry_clear(ctx, R_3011_START);

            s_index = ((uint32_t)(DEV_EEPROM << 24)
                       + ((uint32_t)mbase_block_persistent_eprom << 16)
                       + nd_mb_offset_power_on_sec_accum())
                      - nd_mb_offset_persistent_section_start();
            nd_set_offset_port(port, s_index,
                               (uint8_t *)&nd_mbase_power_on_sec_accum(nd_mb_mbase(ctx)), 4);
        }
    } else if (PowerOffE == record_id) {
        s_index = ((uint32_t)(DEV_EEPROM << 24)
                   + ((uint32_t)mbase_block_persistent_eprom << 16)
                   + nd_mb_offset_power_on_sec_accum())
                  - nd_mb_offset_persistent_section_start();
        nd_get_offset_port(port, s_index, (uint8_t *)&last_poweron_time, 4);

        nd_mbase_active_report_CMDtype(nd_mb_mbase(ctx)) &= ~ACTIVE_REPORT_3011_START;

        if (last_poweron_time >= nd_mbase_active_report_sec_limit(nd_mb_mbase(ctx))) {
            nd_mbase_active_report_CMDtype(nd_mb_mbase(ctx)) |= ACTIVE_REPORT_3011_END;
            dl698_report_retry_clear(ctx, R_3011_END);
        }

        last_poweron_time = 0;
        s_index = ((uint32_t)(DEV_EEPROM << 24)
                   + ((uint32_t)mbase_block_persistent_eprom << 16)
                   + nd_mb_offset_power_on_sec_accum())
                  - nd_mb_offset_persistent_section_start();
        nd_set_offset_port(port, s_index, (uint8_t *)&last_poweron_time, 4);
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
    next = (uint8_t)((sg->work.commit_head + 1u) % STG_REPORT_COMMIT_QUEUE);
    if (next == sg->work.commit_tail) {
        /* Full: the oldest pending id makes room, matching the legacy event
         * FIFO's overwrite-on-full policy. */
        sg->work.commit_tail =
            (uint8_t)((sg->work.commit_tail + 1u) % STG_REPORT_COMMIT_QUEUE);
    }
    sg->work.commit_id[sg->work.commit_head] = record_id;
    sg->work.commit_head = next;
    return 1;
}

/* Called once per main-loop pass; out of line so the commit locals stay off
 * the loop frame. */
int __attribute__((noinline)) nd_event_report_commit_step(void *ctx)
{
    stategrid_context_t *sg = ctx;
    uint16_t record_id;

    if ((sg == NULL) || (sg->work.commit_tail == sg->work.commit_head)) {
        return 0;
    }
    record_id = sg->work.commit_id[sg->work.commit_tail];
    sg->work.commit_tail =
        (uint8_t)((sg->work.commit_tail + 1u) % STG_REPORT_COMMIT_QUEUE);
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
        if ((entry.oad >> 24) != (oad >> 24)) {
            continue;
        }
        if ((entry.oad >> 16) != (oad >> 16)) {
            continue;
        }
        if (((entry.oad >> 13) & 0x07) != ((oad >> 13) & 0x07)) {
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

    if (!nd_event_catalog_lookup(record_id, &entry)) {
        return -1;
    }
    if (get_record_id_info(ctx, entry.oad, &info) < 0) {
        return -1;
    }
    out->save_index = info.save_index;
    out->sequence_index = info.sequence_index;
    out->acc_time = info.acc_time;
    out->event_class = (uint8_t)((entry.oad & 0xF0000000u) == 0x30000000u);
    return 0;
}

int nd_event_report_switch_cleared(void *ctx, uint16_t record_id)
{
    uint32_t bit = (record_id == SwitchOffS) ? RPT_2015_SWITCH_OFF_SUCCEES
                                             : RPT_2015_SWITCH_ON_SUCCEES;
    uint8_t i;

    for (i = 0; i < 4; i++) {
        (nd_mbase_report_2015state(nd_mb_mbase(ctx)))[i] &= ~bit;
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
    uint8_t tmp[10] = {0};

    (void)ctx;
    if (out == NULL || when == NULL || capacity < 13) {
        return -1;
    }
    uint32_to_buf_msb(0x20200200, &out[0]);
    out[4] = 8;
    out[5] = 0x1C;
    rtc_format_change_from_tm((struct tm *)when, tmp);
    mem_swap_cpy(&out[6], &tmp[0], 7);
    return 13;
}

int nd_event_active_report_clear(void *ctx)
{
    nd_mbase_active_report_CMDtype(nd_mb_mbase(ctx)) &=
        ~(ACTIVE_REPORT_3011_END | ACTIVE_REPORT_3011_START);
    return 0;
}
