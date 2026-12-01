#include "targets/stategrid_meter/app/events/event_data_port.h"

#include <string.h>

#include "application/adapters/dl698/event_oad_view.h"
#include "application/adapters/dl698/fr_698_env.h"
#include "application/adapters/dl698/record_capture_view.h"
#include "application/ports/resource_access.h"
#include "components/core/types/utils.h"
#include "domain/events/event_id.h"
#include "targets/stategrid_meter/app/events/gs_record.h"
#include "targets/stategrid_meter/app/port.h"
#include "application/adapters/dl645/fr_645_report.h"
#include "targets/stategrid_meter/app/meter_wire_status.h"
#include "targets/stategrid_meter/app/resource_blocks.h"
#include "targets/stategrid_meter/app/stategrid_context.h"
#include "targets/stategrid_meter/persistence/meter_base_view.h"

static int event_record_mode(void *ctx, uint16_t record_id, uint8_t *mode)
{
    nd_event_catalog_entry_t entry;

    (void)ctx;
    if (!nd_event_catalog_lookup(record_id, &entry)) {
        return -1;
    }
    *mode = entry.mode;
    return 0;
}

static int event_record_slot(void *ctx, uint16_t record_id,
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

static int event_capture_list(void *ctx, uint16_t record_id, uint32_t *list,
                              uint8_t capacity)
{
    nd_event_catalog_entry_t entry;
    uint32_t capture[50 + 1] = { 0 };
    uint8_t count;

    if (capacity == 0) {
        return -1;
    }
    if (!nd_event_catalog_lookup(record_id, &entry)) {
        return -1;
    }
    (void)get_capture_list(ctx, entry.oad, capture, 3);
    count = (uint8_t)capture[0];
    if (count > (uint8_t)(capacity - 1)) {
        count = (uint8_t)(capacity - 1);
    }
    list[0] = count;
    memcpy(&list[1], &capture[1], (size_t)count * sizeof(uint32_t));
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
                                 nd_mb_meter_wr_set_time_flag(ctx) == 0x5A);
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

static int event_capture_value(void *ctx, uint16_t record_id,
                               uint32_t capture_key, uint8_t mode,
                               const uint8_t *payload, uint8_t *out,
                               uint16_t capacity)
{
    uint8_t tmpbuf[SINGLE_CAPTURE_MAXLEN];
    int16_t single_len = 0;
    uint32_t obj;
    uint8_t scheme_valid;
    uint8_t scheme_invalid_wr_flag;
    int ret;

    obj = event_capture_change(ctx, capture_key, record_id);
    scheme_valid = event_check_scheme(mode, obj, record_id);
    scheme_invalid_wr_flag = 1;
    if ((mode == ND_EVENT_MODE_END) && (scheme_valid == 0)) {
        scheme_invalid_wr_flag = 0;
    }

    if (scheme_valid) {
        if (payload != NULL) {
            if (obj == buf_to_uint32_msb((uint8_t *)&payload[0])) {
                single_len = payload[4];
                ndv_memcopy(tmpbuf, (uint8_t *)&payload[5], single_len);
            }
        }
        if (single_len == 0) {
            single_len = nd_get(ctx, obj, tmpbuf, capacity, NULL);
        }
        if ((single_len > 0) && (single_len < (int16_t)sizeof(tmpbuf))) {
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

static int event_sequence_next(void *ctx, uint16_t record_id, uint8_t *out)
{
    const nd_resource_port_t *port =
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
                     (uint8_t *)&nd_mb_minute_freeze_seq(ctx)[seq_id
                                                              - MinuteFreeze1_seq],
                     4);
        nd_mb_minute_freeze_seq(ctx)[seq_id - MinuteFreeze1_seq]++;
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

static int event_report_committed(void *ctx, uint16_t record_id)
{
    const nd_resource_port_t *port =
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
    report_3320list_add(ctx, oad | (event_scheme << 13));
    if (PowerOffS == record_id) {
        if ((*nd_fr698_power_state(ctx) == ND_WIRE_POWER_ON)
            && (nd_mb_power_on_sec_accum(ctx)
                >= nd_mb_active_report_sec_limit(ctx))) {
            nd_mb_active_report_cmdtype(ctx) |= ACTIVE_REPORT_3011_START;
            nd_mb_active_report_cmdtype(ctx) &= ~ACTIVE_REPORT_3011_END;
            clear_active_report_time_count(ctx, R_3011_START);

            s_index = ((uint32_t)(DEV_EEPROM << 24)
                       + ((uint32_t)mbase_block_persistent_eprom << 16)
                       + nd_mb_offset_power_on_sec_accum())
                      - nd_mb_offset_persistent_section_start();
            nd_set_offset_port(port, s_index,
                               (uint8_t *)&nd_mb_power_on_sec_accum(ctx), 4);
        }
    } else if (PowerOffE == record_id) {
        s_index = ((uint32_t)(DEV_EEPROM << 24)
                   + ((uint32_t)mbase_block_persistent_eprom << 16)
                   + nd_mb_offset_power_on_sec_accum())
                  - nd_mb_offset_persistent_section_start();
        nd_get_offset_port(port, s_index, (uint8_t *)&last_poweron_time, 4);

        nd_mb_active_report_cmdtype(ctx) &= ~ACTIVE_REPORT_3011_START;

        if (last_poweron_time >= nd_mb_active_report_sec_limit(ctx)) {
            nd_mb_active_report_cmdtype(ctx) |= ACTIVE_REPORT_3011_END;
            clear_active_report_time_count(ctx, R_3011_END);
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

static const nd_event_data_port_t event_data_table = {
    .record_mode = event_record_mode,
    .record_slot = event_record_slot,
    .capture_list = event_capture_list,
    .capture_value = event_capture_value,
    .sequence_next = event_sequence_next,
    .report_committed = event_report_committed,
};

const nd_event_data_port_t *nd_event_data_port(void)
{
    return &event_data_table;
}
