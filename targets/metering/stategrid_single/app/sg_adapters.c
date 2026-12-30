/* Unified State Grid cardinality-1 adapters:
 *   - event data port (nd_event_*, sg_event_seq_*)
 *   - freeze data port (sg_freeze_*, nd_freeze_data_port)
 *   - display data port (sg_display_*, nd_display_data_port)
 *   - display control (check_RtcBat_volt, backlight_pro)
 *   - relay control (save_relay_state, relay_control_second, relay_control_led)
 *   - meter base view & queries (nd_mb_*)
 */

#include "targets/metering/stategrid_single/app/sg_adapters.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "components/core/ports/meter_base_queries.h"
#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/app_config.h"
#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"
#include "components/profiles/stategrid_single/include/dl698_report_port.h"
#include "components/profiles/stategrid_single/include/event_data_port.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "components/profiles/stategrid_single/include/freeze_data_port.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/message.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_object_port.h"
#include "domains/power_control/load_control/load_control.h"
#include "domains/telemetry/events/event_id.h"
#include "targets/metering/stategrid_single/app/display/backlight.h"
#include "targets/metering/stategrid_single/app/display/backlight_control.h"
#include "targets/metering/stategrid_single/app/display/display_data_port.h"
#include "targets/metering/stategrid_single/app/display_control_adapter.h"
#include "targets/metering/stategrid_single/app/events/events_applications.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "targets/metering/stategrid_single/app/metering_energy_adapter.h"
#include "targets/metering/stategrid_single/app/relay_control_adapter.h"
#include "targets/metering/stategrid_single/app/relay_control_ui.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/board/board_io.h"
#include "targets/metering/stategrid_single/board/board_state.h"
#include "targets/metering/stategrid_single/board/relay_config.h"
#include "targets/metering/stategrid_single/protocol698/event_oad_view.h"
#include "targets/metering/stategrid_single/protocol698/record_capture_view.h"
#include "targets/metering/stategrid_single/protocol698/resource_map.h"
#include "targets/metering/stategrid_single/tools/app_resource_tool/resource_tool.h"

#define MBASE_OF(ctx) (((stategrid_context_t *)(ctx))->mbase)
#define PERSISTENT_OFF(offset) \
    ((uint16_t)((uint32_t)(offset) - nd_mbase_offset_persistent_section_start()))

/* -------------------------------------------------------------------------
 * Shared helpers
 * ------------------------------------------------------------------------- */

static __attribute__((noinline)) void sg_persist_io(
    void *ctx, uint32_t off, uint8_t *buf, uint16_t len, uint8_t is_write)
{
    sg_ee_region_io(ctx, SG_EE_PERSIST, PERSISTENT_OFF(off), buf, len, is_write);
}

static __attribute__((noinline)) void sg_datetime_payload(
    uint32_t oad, const struct tm *when, int round_minute, uint8_t *out)
{
    uint8_t tmp[7];

    uint32_to_buf_msb(oad, &out[0]);
    out[4] = 8u;
    out[5] = 0x1Cu;
    rtc_format_change_from_tm((struct tm *)(uintptr_t)when, tmp);
    if (round_minute) {
        tmp[0] = 0u;
    }
    mem_swap_cpy(&out[6], &tmp[0], 7u);
}

/* -------------------------------------------------------------------------
 * Event data adapter (event_data_port.h)
 * ------------------------------------------------------------------------- */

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
    (void)sg_param_read(instance, seq, (uint8_t *)&sequence, sizeof(sequence));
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

static __attribute__((noinline)) void active_cmd_update(
    struct mbase_control_block_t *m, uint16_t set, uint16_t clear)
{
    nd_mbase_active_report_CMDtype(m) =
        (uint16_t)((nd_mbase_active_report_CMDtype(m) | set) & ~clear);
}

static uint8_t event_capture_kind(uint16_t record_id)
{
    if (record_id == MeterWrS) return 0x11u;
    if (record_id == MeterWrR) return 0x32u;
    if (record_id == SetTimeS || record_id == BroadcastTimeS) return 0x50u;
    if (record_id == MeterWr645S) return 0x21u;
    if (record_id == MeterWr645R) return 0x42u;
    return 0x02u;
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

/* Small-capacity callers get a scratch list because get_capture_list writes
 * up to 50 keys regardless of the destination. The record pass passes the
 * full work-area list, so LTO drops this cold branch and its 204 B frame from
 * the event-record path. */
static __attribute__((noinline)) int capture_list_narrow(void *ctx,
                                                         uint32_t oad,
                                                         uint32_t *list,
                                                         uint8_t capacity)
{
    uint32_t capture[50 + 1];
    uint8_t count;

    capture[0] = 0u;
    (void)get_capture_list(ctx, oad, capture, 3u);
    count = (uint8_t)capture[0];
    if (count > (uint8_t)(capacity - 1u)) {
        count = (uint8_t)(capacity - 1u);
    }
    list[0] = count;
    memcpy(&list[1], &capture[1], (size_t)count * sizeof(uint32_t));
    return 0;
}

int nd_event_capture_list(void *ctx, uint16_t record_id, uint32_t *list,
                          uint8_t capacity)
{
    nd_event_catalog_entry_t entry;

    if (capacity == 0u) {
        return -1;
    }
    if (!nd_event_catalog_lookup(record_id, &entry)) {
        return -1;
    }
    if (capacity <= 50u) {
        return capture_list_narrow(ctx, entry.oad, list, capacity);
    }
    list[0] = 0u;
    (void)get_capture_list(ctx, entry.oad, list, 3u);
    if (list[0] > (uint32_t)(capacity - 1u)) {
        list[0] = (uint32_t)(capacity - 1u);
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

    if (sg == NULL) {
        return -1;
    }
    uint8_t *tmpbuf = sg->work.work.record.capture_value;
    if (capacity > STG_EVENT_CAPTURE_VALUE_MAX) {
        capacity = STG_EVENT_CAPTURE_VALUE_MAX;
    }
    uint8_t km = event_capture_kind(record_id);
    nd_record_capture_kind_t capture_kind =
        (nd_record_capture_kind_t)(km & 0x0Fu);
    nd_record_kind_t scheme_kind = (nd_record_kind_t)(km >> 4);
    uint32_t obj = nd_record_capture_oad(
        capture_kind, capture_key,
        nd_mbase_MeterWr_SetTime_flag(MBASE_OF(ctx)) == 0x5Au);
    uint8_t scheme_valid = nd_record_capture_visible(mode, obj, scheme_kind);
    uint8_t wr_flag = (uint8_t)((mode != ND_EVENT_MODE_END) || scheme_valid);
    uint8_t *des;
    uint8_t *src;
    enum format_conversion_mode fmt;

    if (scheme_valid) {
        if (payload != NULL
            && obj == buf_to_uint32_msb((uint8_t *)(uintptr_t)&payload[0])) {
            single_len = (int16_t)payload[4];
            if (single_len > (int16_t)STG_EVENT_CAPTURE_VALUE_MAX) {
                single_len = 0;
            } else {
                ndv_memcopy(tmpbuf, (uint8_t *)(uintptr_t)&payload[5],
                            (uint32_t)single_len);
            }
        }
        if (single_len == 0) {
            single_len = (int16_t)nd_sg698_read_oad(ctx, obj, tmpbuf, capacity);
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
    if (single_len > 0
        && (!scheme_valid || single_len < (int16_t)STG_EVENT_CAPTURE_VALUE_MAX)) {
        int ret = record_change_format(ctx, des, src, obj, 0u, fmt);
        if (ret >= 0) {
            single_len = (int16_t)ret;
        } else if (scheme_valid) {
            memcpy(out, tmpbuf, (size_t)single_len);
        }
    }
    if (single_len > 0) {
        if (!scheme_valid && wr_flag) {
            memset(out, 0xFF, (size_t)single_len);
        }
        return single_len;
    }
    if (scheme_valid || wr_flag) {
        out[0] = 0u;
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
    mem_swap_cpy(out, (uint8_t *)&sequence, 4u);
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
    uint32_t off = nd_mbase_offset_power_on_sec_accum();
    if (PowerOffS == record_id) {
        if ((((stategrid_context_t *)ctx)->ac_power_status == ND_WIRE_POWER_ON)
            && (nd_mbase_power_on_sec_accum(m)
                >= nd_mbase_active_report_sec_limit(m))) {
            active_cmd_update(m, ACTIVE_REPORT_3011_START,
                              ACTIVE_REPORT_3011_END);
            dl698_report_retry_clear(ctx, R_3011_START);
            sg_persist_io(ctx, off,
                          (uint8_t *)&nd_mbase_power_on_sec_accum(m), 4u, 1u);
        }
    } else if (PowerOffE == record_id) {
        uint32_t last_poweron_time = 0u;
        sg_persist_io(ctx, off, (uint8_t *)&last_poweron_time, 4u, 0u);
        int expired = last_poweron_time >= nd_mbase_active_report_sec_limit(m);
        active_cmd_update(m, expired ? ACTIVE_REPORT_3011_END : 0u,
                          ACTIVE_REPORT_3011_START);
        if (expired) {
            dl698_report_retry_clear(ctx, R_3011_END);
        }
        last_poweron_time = 0u;
        sg_persist_io(ctx, off, (uint8_t *)&last_poweron_time, 4u, 1u);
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
    uint8_t next = (uint8_t)((ht[0] + 1u) % STG_REPORT_COMMIT_QUEUE);
    if (next == ht[1]) {
        /* Overwrite oldest on full, matching the legacy event FIFO policy. */
        ht[1] = (uint8_t)((ht[1] + 1u) % STG_REPORT_COMMIT_QUEUE);
    }
    sg->work.commit_id[ht[0]] = record_id;
    ht[0] = next;
    return 1;
}

/* Called once per main-loop pass; out of line so commit locals stay off the
 * loop frame. */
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
    ht[1] = (uint8_t)((ht[1] + 1u) % STG_REPORT_COMMIT_QUEUE);
    return nd_event_report_committed(ctx, record_id);
}

int nd_event_record_id_from_oad(void *ctx, uint32_t oad, uint16_t *record_id)
{
    nd_event_catalog_entry_t entry;

    (void)ctx;
    for (uint16_t id = 0u; id < RECORD_ID_END; id++) {
        if (!nd_event_catalog_lookup(id, &entry)) {
            continue;
        }
        if (((entry.oad ^ oad) & 0xFFFFE000u) != 0u) {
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

    for (uint8_t i = 0u; i < 4u; i++) {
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
 * Freeze data adapter (freeze_data_port.h)
 * ------------------------------------------------------------------------- */

static const uint8_t k_freeze_oad_hi[6] = {
    0x02u, 0x03u, 0x04u, 0x06u, 0x05u, 0x00u,
};
static const uint8_t k_freeze_record[6] = {
    MinuteFreeze1, HourFreeze, DayFreeze, MonthFreeze, BillFreeze,
    InstantFreeze,
};

int sg_freeze_record_info(void *ctx, nd_freeze_key_t key,
                          nd_freeze_record_info_t *out)
{
    struct record_storage_id_info_t info;
    uint8_t kind = key.kind;
    uint8_t scheme = key.scheme;

    if (out == NULL || kind >= 6u) {
        return -1;
    }
    uint32_t oad = 0x50000200u | ((uint32_t)k_freeze_oad_hi[kind] << 16);
    if (kind == ND_FREEZE_MINUTE) {
        oad += (uint32_t)(scheme & 0x07u) << 13;
    }
    if (get_record_id_info(ctx, oad, &info) < 0) {
        return -1;
    }
    uint8_t on_flash = (uint8_t)(kind <= ND_FREEZE_MONTH);
    uint16_t record_id = (uint16_t)info.save_index;
    out->save_index = info.save_index;
    out->sequence_index = info.sequence_index;
    out->capture_index = info.capture_index;
    out->depth_index = info.depth_index;
    out->on_flash = on_flash;
    if (kind == ND_FREEZE_MINUTE) {
        out->area_bytes = (uint32_t)MinuteFreeze_SECTION_SIZE * 4096u;
        out->default_depth = 0u;
        return 0;
    }
    uint32_t addr = 0u;
    out->area_bytes = 0u;
    out->default_depth = 0u;
    int ret = on_flash
        ? supply_event_flash_2_info(ctx, record_id, &addr, &out->area_bytes,
                                    &out->default_depth)
        : supply_event_info(ctx, record_id, &addr, &out->area_bytes,
                            &out->default_depth);
    return ret < 0 ? -1 : 0;
}

int sg_freeze_capture_bytes(void *ctx, uint8_t scheme, const uint8_t *capture,
                            uint32_t *out)
{
    uint8_t *tmpbuf =
        ctx != NULL ? ((stategrid_context_t *)ctx)->work.work.record.capture_value
                    : NULL;
    uint32_t offset = 5u + 5u;

    if (capture == NULL || out == NULL) {
        return -1;
    }
    const uint8_t *p = capture + 1;
    for (uint8_t n = capture[0]; n != 0u; n--, p += 4) {
        uint32_t obj = buf_to_uint32_msb((uint8_t *)(uintptr_t)p);
        if ((uint8_t)((obj >> 13) & 0x07u) != scheme) {
            continue;
        }
        int16_t len = nd_size(ctx, tmpbuf, obj);
        if (len > 0) {
            int ret = record_change_format(ctx, NULL, NULL, obj, 0u,
                                           RFC_GET_STORE_LEN);
            if (ret >= 0) {
                len = (int16_t)ret;
            }
        } else {
            len = 1;
        }
        offset += (uint32_t)len;
    }
    *out = offset;
    return 0;
}

int sg_freeze_record_create(void *ctx, nd_freeze_key_t key,
                            const struct tm *when)
{
    uint8_t payload[20];
    uint8_t kind = key.kind;
    uint8_t scheme = key.scheme;
    uint8_t *arg = NULL;

    if (kind >= 6u) {
        return -1;
    }
    uint16_t record_id = kind == ND_FREEZE_MINUTE
                             ? (uint16_t)(MinuteFreeze1 + (scheme & 0x07u))
                             : k_freeze_record[kind];
    if (when != NULL) {
        sg_datetime_payload(0x20210200u, when, kind == ND_FREEZE_INSTANT,
                            payload);
        arg = payload;
    }
    (void)recv_record_process(ctx, record_id, arg);
    return 0;
}

int sg_freeze_last_sequence(void *ctx, uint8_t scheme, uint32_t *out)
{
    uint8_t buf[20];

    buf[2] = 0u;
    buf[3] = 0u;
    buf[4] = 0u;
    buf[5] = 0u;
    if (out == NULL) {
        return -1;
    }
    int ret = stategrid_dl698_read_record_data(
        ctx, buf, 0x50020200u,
        0x20230200u + ((uint32_t)(scheme & 0x07u) << 13), 1u, sizeof(buf));
    if (ret <= 0) {
        return -1;
    }
    *out = buf_to_uint32_msb(buf + 1 + CIRCULAR_OFFSET_SEQUENCE);
    return 0;
}

int sg_freeze_time_change_markers(void *ctx, uint32_t *before_seconds,
                                  uint32_t *after_seconds)
{
    uint8_t buffer[7];

    if (before_seconds == NULL || after_seconds == NULL) {
        return -1;
    }
    for (uint8_t i = 0u; i < 2u; i++) {
        if (sg_param_read(ctx, (uint16_t)(BeforSetT_Time + i), buffer,
                          sizeof(buffer)) < 0) {
            return -1;
        }
        *(i == 0u ? before_seconds : after_seconds) = dt_buf_to_second(buffer);
    }
    return 0;
}

static const nd_freeze_data_port_t freeze_data_table = {
    .record_info = sg_freeze_record_info,
    .capture_bytes = sg_freeze_capture_bytes,
    .record_create = sg_freeze_record_create,
    .last_sequence = sg_freeze_last_sequence,
    .time_change_markers = sg_freeze_time_change_markers,
};

const nd_freeze_data_port_t *nd_freeze_data_port(void)
{
    return &freeze_data_table;
}

/* -------------------------------------------------------------------------
 * Display data adapter (display_data_port.h)
 * ------------------------------------------------------------------------- */

static uint32_t display_energy_oad(nd_display_energy_dir_t direction,
                                   uint8_t tariff)
{
    uint32_t id = ((unsigned int)direction > 2u) ? 0u : (uint32_t)direction;
    return (id << 20) + 0x400u + tariff;
}

int sg_display_energy(void *ctx, nd_display_energy_dir_t direction,
                      uint8_t tariff, uint8_t *out)
{
    return nd_sg698_read_oad(ctx, display_energy_oad(direction, tariff),
                             out, 32u);
}

int sg_display_settlement(void *ctx, nd_display_energy_dir_t direction,
                          uint8_t tariff, uint8_t months_ago,
                          uint8_t *out, uint16_t capacity)
{
    return stategrid_dl698_read_record_data(
        ctx, out, 0x50050200u, display_energy_oad(direction, tariff),
        months_ago, capacity);
}

int sg_display_identity(void *ctx, nd_display_identity_t item, uint8_t *out)
{
    uint32_t oad;

    if (item == ND_DISPLAY_ID_METER_CONSTANT) {
        oad = 0x41090200u;
    } else if ((unsigned int)item - 1u > 2u) {
        return -1;
    } else {
        oad = 0x40000200u + ((uint32_t)item << 16);
    }
    return nd_sg698_read_oad(ctx, oad, out, 64u);
}

static const nd_display_data_port_t display_data_table = {
    .energy = sg_display_energy,
    .settlement = sg_display_settlement,
    .identity = sg_display_identity,
};

const nd_display_data_port_t *nd_display_data_port(void)
{
    return &display_data_table;
}

/* -------------------------------------------------------------------------
 * Display control adapter (display_control_adapter.h)
 * ------------------------------------------------------------------------- */

void check_RtcBat_volt(stategrid_context_t *instance)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    stategrid_board_state_t *board = stategrid_board_root();
    nd_rtc_battery_state_t battery_state = {
        .undervoltage = nd_mbase_RtcBat_UnderV_state(m),
        .counter = board->app.rtc_battery_counter,
    };

    nd_rtc_battery_tick(nd_mbase_voltage_battery(m),
                        RtcBat_Low_Level_Dwn, RtcBat_Low_Level_Up,
                        &battery_state);
    board->app.rtc_battery_counter = battery_state.counter;
    nd_mbase_RtcBat_UnderV_state(m) = battery_state.undervoltage;
}

__attribute__((noinline))
int backlight_pro(stategrid_context_t *instance, void *task,
                  struct message_t *mesg)
{
    (void)task;
    (void)mesg;
    struct mbase_control_block_t *m = MBASE_OF(instance);
    nd_backlight_inputs_t inputs = {
        .page_id = nd_mbase_Page_ID(m),
        .remote_alarm = (nd_mbase_sta(m) & F_RemoteAlarm) != 0,
        .alarm_minutes_active = nd_mbase_alarmmin(m) > 0,
        .current_limit_active = nd_mbase_imaxmin(m) > 0,
        .alarm_word = nd_mbase_blt_alarm(m),
        .rtc_battery_undervoltage = nd_mbase_RtcBat_UnderV_state(m) != 0,
    };
    uint16_t timer = nd_mbase_BackLightTmr(m);
    int on = nd_backlight_tick(&inputs, &timer);

    nd_mbase_BackLightTmr(m) = timer;
    nd_backlight_set(stategrid_backlight_port(instance), on);
    return on;
}

/* -------------------------------------------------------------------------
 * Relay control adapter (relay_control_adapter.h)
 * ------------------------------------------------------------------------- */

#define sg_relay_off_chk (stategrid_board_root()->relay_off_chk)
#define sg_relay_on_chk (stategrid_board_root()->relay_on_chk)

void save_relay_state(stategrid_context_t *instance)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    uint16_t len = (uint16_t)(nd_mbase_offset_sta() - nd_mbase_offset_cmd()
                              + sizeof(nd_mbase_sta(m)));

    sg_persist_io(stategrid_resource_port(instance), nd_mbase_offset_cmd(),
                  (uint8_t *)&nd_mbase_cmd(m), len, 1u);
}

__attribute__((noinline))
void relay_control_second(void *instance)
{
    stategrid_context_t *ctx = (stategrid_context_t *)instance;
    struct mbase_control_block_t *m = ctx->mbase;
    load_control_state_t *state = ctx->relay_control;
    nd_load_inputs_t inputs;
    nd_load_actions_t actions;

    if (state == NULL) {
        return;
    }

    inputs.current = nd_mbase_current_l(m);
    inputs.voltage = nd_mbase_voltage_ac(m);
    inputs.volt_low = nd_mbase_volt_78(m);
    inputs.volt_high = nd_mbase_volt_120(m);
    inputs.protection_current = nd_mbase_I_Prot(m);
    inputs.protection_minutes = nd_mbase_Prot_time(m);
    inputs.factory_mode = nd_mbase_factor_mode(m);
    uint8_t command = nd_mbase_sta(m);
    uint8_t voltage_ok = (uint8_t)(inputs.factory_mode
                                   || (inputs.voltage >= inputs.volt_low
                                       && inputs.voltage <= inputs.volt_high));

    load_control_set_timers(state, nd_mbase_alarmmin(m), nd_mbase_imaxmin(m),
                            nd_mbase_limitmin(m));
    relay_control_ui_key_tick(&ctx->relay_ui, &command,
                              (uint8_t)nd_board_key_pressed(), voltage_ok);
    load_control_set_command(state, command);
    load_control_set_meter_clear(state,
                                 (uint8_t)(nd_mbase_meterclear(m) == 0x5Au));
    if (nd_mbase_relay_do(m) == 0x5Au) {
        load_control_request_repeat(state);
    }

    load_control_second(state, &inputs, &actions);

    nd_mbase_alarmmin(m) = load_control_alarm_minutes(state);
    nd_mbase_imaxmin(m) = load_control_current_limit_minutes(state);
    nd_mbase_limitmin(m) = load_control_limit_minutes(state);
    nd_mbase_sta(m) = load_control_command(state);

    if (actions.connect || actions.disconnect) {
        if (actions.connect) {
            Magnetic_hold_relay_connect();
        }
        if (actions.disconnect) {
            Magnetic_hold_relay_disconnect();
        }
        sg_relay_off_chk = 0u;
        sg_relay_on_chk = 0u;
    }
    if (actions.event_switch_on) {
        send_event_mesg_pro(instance, NULL, SwitchOnS, NULL, 1);
        nd_mbase_switch_on_succees(m) = 0x5Au;
    }
    if (actions.event_switch_off) {
        send_event_mesg_pro(instance, NULL, SwitchOffS, NULL, 1);
        nd_mbase_switch_off_succees(m) = 0x5Au;
    }
    if (actions.transition) {
        nd_mbase_relayerr_record(m) = 0x5Au;
        nd_mbase_relay_do(m) = 0u;
    } else if (nd_mbase_relay_do(m) == 0x5Au
               && (actions.connect || actions.disconnect)) {
        nd_mbase_relay_do(m) = 0u;
    }
    if (voltage_ok) {
        nd_mbase_meterclear(m) = 0u;
    }
}

static void report_switch_success(void *instance, uint8_t *flag, uint32_t code)
{
    if (*flag == 0x5Au) {
        *flag = 0u;
        report_645state_judge(instance, code);
        stategrid_report_2015_state_update(instance, code);
    }
}

__attribute__((noinline))
void relay_control_led(void *instance)
{
    stategrid_context_t *ctx = (stategrid_context_t *)instance;
    struct mbase_control_block_t *m = ctx->mbase;
    load_control_state_t *state = ctx->relay_control;
    nd_load_feedback_inputs_t inputs;
    nd_load_feedback_t feedback;

    if (nd_mbase_Page_ID(m) == 0xFFFFu) {
        nd_board_relay_led_set(1);
        return;
    }
    if (state == NULL) {
        return;
    }

    inputs.active_power = nd_mbase_active_power(m);
    inputs.current = nd_mbase_current_l(m);
    inputs.relay_off_elapsed = sg_relay_off_chk;
    inputs.relay_on_elapsed = sg_relay_on_chk;
    inputs.feedback_threshold = Relay_Ck_Time;
    inputs.min_current = MIN_CURRENT;
    inputs.suppress_feedback = (uint8_t)(ctx->relay_ui.led_flash > 0u);

    load_control_feedback(state, &inputs, &feedback);

    uint8_t relay_true = load_control_relay_true(state);
    relay_control_led_t led = relay_control_ui_led(
        &ctx->relay_ui, load_control_command(state), relay_true,
        ctx->time.tm_sec);
    nd_mbase_relay_true_sta(m) = relay_true;
    nd_board_relay_led_set(led.led_on);
    if (led.led_blink) {
        return;
    }

    nd_mbase_SwitchErrS_status(m) = feedback.misoperation;
    if (feedback.event_switch_off) {
        report_switch_success(instance, &nd_mbase_switch_off_succees(m),
                              RPT_2015_SWITCH_OFF_SUCCEES);
    }
    if (feedback.event_switch_on) {
        report_switch_success(instance, &nd_mbase_switch_on_succees(m),
                              RPT_2015_SWITCH_ON_SUCCEES);
    }
}

/* -------------------------------------------------------------------------
 * Meter base view & queries adapter (meter_base_view.h, meter_base_queries.h)
 * ------------------------------------------------------------------------- */

__attribute__((noinline))
struct mbase_control_block_t *nd_mb_mbase(void *instance)
{
    stategrid_context_t *ctx = instance;
    return ctx != NULL ? ctx->mbase : NULL;
}

static int32_t mb_get32(void *instance, uint32_t off)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    return m != NULL ? (int32_t)*(const uint32_t *)(const void *)((const uint8_t *)m + off) : 0;
}

static int32_t mb_get16(void *instance, uint32_t off)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    return m != NULL ? (int32_t)*(const uint16_t *)(const void *)((const uint8_t *)m + off) : 0;
}

static int32_t mb_get8(void *instance, uint32_t off)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    return m != NULL ? (int32_t)*((const uint8_t *)m + off) : 0;
}

static void mb_set32(void *instance, uint32_t off, int32_t value)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (m != NULL) {
        *(uint32_t *)(void *)((uint8_t *)m + off) = (uint32_t)value;
    }
}

static void mb_set16(void *instance, uint32_t off, int32_t value)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (m != NULL) {
        *(uint16_t *)(void *)((uint8_t *)m + off) = (uint16_t)value;
    }
}

static void mb_set8(void *instance, uint32_t off, int32_t value)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (m != NULL) {
        *((uint8_t *)m + off) = (uint8_t)value;
    }
}

uint32_t (*nd_mb_connect_timeout_ptr(void *instance))[2]
{
    return nd_mbase_connect_timeout(nd_mb_mbase(instance));
}

uint32_t (*nd_mb_esam_connect_timeout_ptr(void *instance))[2]
{
    return nd_mbase_esam_connect_timeout(nd_mb_mbase(instance));
}

uint8_t (*nd_mb_connect_status_ptr(void *instance))[2]
{
    return nd_mbase_connect_status(nd_mb_mbase(instance));
}

uint32_t (*nd_mb_connect_timeout_cnt_ptr(void *instance))[2]
{
    return nd_mbase_connect_timeout_cnt(nd_mb_mbase(instance));
}

int nd_mb_get_valid(void *instance)
{
    return nd_mb_mbase(instance) != NULL;
}

int nd_mb_valid(void *instance)
{
    return nd_mb_mbase(instance) != NULL;
}

void nd_mb_save_report_2015_state(void *instance)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (m == NULL) {
        return;
    }
    sg_persist_io(stategrid_resource_port((stategrid_context_t *)instance),
                  nd_mbase_offset_report_2015state(),
                  (uint8_t *)&nd_mbase_report_2015state(m)[0], 16u, 1u);
}

void nd_mb_save_active_report_state(void *instance)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (m == NULL) {
        return;
    }
    uint16_t len = (uint16_t)(nd_mbase_offset_active_report_retry_cnt()
                              - nd_mbase_offset_active_report_CMDtype()
                              + sizeof(nd_mbase_active_report_retry_cnt(m)));

    sg_persist_io(stategrid_resource_port((stategrid_context_t *)instance),
                  nd_mbase_offset_active_report_CMDtype(),
                  (uint8_t *)&nd_mbase_active_report_CMDtype(m), len, 1u);
}

uint32_t nd_mb_offset_limit_t_max(void) { return nd_mbase_offset_Limit_T_Max(); }
uint32_t nd_mb_offset_limit_t_min(void) { return nd_mbase_offset_Limit_T_Min(); }
uint32_t nd_mb_offset_active_energy_cal_word(void) { return nd_mbase_offset_active_energy_cal_word(); }
uint32_t nd_mb_offset_lcd_autodis_list_num(void) { return nd_mbase_offset_lcd_autodis_list_num(); }
uint32_t nd_mb_offset_lcd_poweron_all_dis_time(void) { return nd_mbase_offset_lcd_poweron_all_dis_time(); }
uint32_t nd_mb_offset_baut_rs485(void) { return nd_mbase_offset_Baut_rs485(); }
uint32_t nd_mb_offset_factor_mode(void) { return nd_mbase_offset_factor_mode(); }
uint32_t nd_mb_offset_lcd_autodis_keep_sec(void) { return nd_mbase_offset_lcd_autodis_keep_sec(); }
uint32_t nd_mb_offset_lcd_keydis_keep_sec(void) { return nd_mbase_offset_lcd_keydis_keep_sec(); }
uint32_t nd_mb_offset_lcd_keydis_list_num(void) { return nd_mbase_offset_lcd_keydis_list_num(); }
uint32_t nd_mb_offset_baut_plc(void) { return nd_mbase_offset_Baut_plc(); }
uint32_t nd_mb_offset_meter_no(void) { return nd_mbase_offset_meterNo(); }
uint32_t nd_mb_offset_relay_ctl_mode(void) { return nd_mbase_offset_relay_ctl_mode(); }
uint32_t nd_mb_offset_over_current_threshold(void) { return nd_mbase_offset_OverCurrent_threshold(); }
uint32_t nd_mb_offset_zero_line_errs_duration_para(void) { return nd_mbase_offset_ZeroLineErrS_duration_para(); }
uint32_t nd_mb_offset_report_2015mode(void) { return nd_mbase_offset_report_2015mode(); }
uint32_t nd_mb_offset_persistent_section_start(void) { return nd_mbase_offset_persistent_section_start(); }
uint32_t nd_mb_offset_sta(void) { return nd_mbase_offset_sta(); }
uint32_t nd_mb_offset_tsa(void) { return nd_mbase_offset_tsa(); }
uint32_t nd_mb_offset_no_filt(void) { return nd_mbase_offset_no_filt(); }
uint32_t nd_mb_offset_report_mode_645(void) { return nd_mbase_offset_report_mode_645(); }
uint32_t nd_mb_offset_energy_point(void) { return nd_mbase_offset_energy_point(); }
uint32_t nd_mb_offset_over_current_duration_para(void) { return nd_mbase_offset_OverCurrent_duration_para(); }
uint32_t nd_mb_offset_power_point(void) { return nd_mbase_offset_power_point(); }
uint32_t nd_mb_offset_active_report_sec_limit(void) { return nd_mbase_offset_active_report_sec_limit(); }
uint32_t nd_mb_offset_lcd_12_mean(void) { return nd_mbase_offset_lcd_12_mean(); }
uint32_t nd_mb_offset_active_flag(void) { return nd_mbase_offset_active_flag(); }
uint32_t nd_mb_offset_minute_freeze_seq(void) { return nd_mbase_offset_minute_freeze_seq(); }
uint32_t nd_mb_offset_power_on_sec_accum(void) { return nd_mbase_offset_power_on_sec_accum(); }
uint32_t nd_mb_offset_record_rollback_flag(void) { return nd_mbase_offset_record_rollback_flag(); }

int64_t nd_mb_cal_active_energy(void *instance, uint8_t fee, uint8_t type)
{
    return Get_Cal_Active_Energy_T(instance, fee, type);
}

int64_t nd_mb_active_energy_tabc(void *instance, uint8_t phase, uint8_t fee,
                                 uint8_t type, uint8_t pn)
{
    return Get_Active_Energy_TABC(instance, phase, fee, type, pn);
}

int32_t nd_mb_get_voltage_battery(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_voltage_battery());
}

int32_t nd_mb_get_esam_chip_abnormal(void *instance)
{
    return nd_wire_status_to_semantic((uint8_t)mb_get8(
        instance, nd_mbase_offset_esam_chip_abnormal()));
}

int32_t nd_mb_get_auth_on(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_AuthOn());
}

int32_t nd_mb_get_term_auth_timeout(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_term_auth_timeout());
}

void nd_mb_set_term_auth_timeout(void *instance, int32_t value)
{
    mb_set32(instance, nd_mbase_offset_term_auth_timeout(), value);
}

int32_t nd_mb_get_infrared_auth_timeout(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_infrared_auth_timeout());
}

int32_t nd_mb_get_factor_mode(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_factor_mode());
}

int32_t nd_mb_get_key_state(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_key_state());
}

void nd_mb_set_backlight_tmr(void *instance, int32_t value)
{
    mb_set16(instance, nd_mbase_offset_BackLightTmr(), value);
}

void nd_mb_set_commdisp_ir485(void *instance, int32_t value)
{
    mb_set8(instance, nd_mbase_offset_commdisp_ir485(), value);
}

void nd_mb_set_commdisp_plc(void *instance, int32_t value)
{
    mb_set8(instance, nd_mbase_offset_commdisp_plc(), value);
}

int32_t nd_mb_get_lcd_autodis_keep_sec(void *instance)
{
    return mb_get16(instance, nd_mbase_offset_lcd_autodis_keep_sec());
}

int32_t nd_mb_get_lcd_autodis_list_num(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_lcd_autodis_list_num());
}

int32_t nd_mb_get_power_on_sec_accum(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_power_on_sec_accum());
}

int32_t nd_mb_get_poweron_active_report_dly(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_poweron_active_report_dly());
}

int32_t nd_mb_get_active_report_sec_limit(void *instance)
{
    return mb_get16(instance, nd_mbase_offset_active_report_sec_limit());
}

int32_t nd_mb_get_active_report_cmdtype(void *instance)
{
    return mb_get16(instance, nd_mbase_offset_active_report_CMDtype());
}

void nd_mb_set_active_report_cmdtype(void *instance, int32_t value)
{
    mb_set16(instance, nd_mbase_offset_active_report_CMDtype(), value);
}

int32_t nd_mb_get_report_2015_cache(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_report_2015state_cache());
}

void nd_mb_set_report_2015_cache(void *instance, int32_t value)
{
    mb_set32(instance, nd_mbase_offset_report_2015state_cache(), value);
}

int32_t nd_mb_get_report_2015_mode(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_report_2015mode());
}

int32_t nd_mb_get_report_piid(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_report_piid());
}

void nd_mb_set_report_piid(void *instance, int32_t value)
{
    mb_set8(instance, nd_mbase_offset_report_piid(), value);
}

int32_t nd_mb_get_power_state(void *instance)
{
    if (nd_mb_mbase(instance) == NULL) {
        return 0;
    }
    return nd_wire_power_to_semantic(
        ((stategrid_context_t *)instance)->ac_power_status);
}

int32_t nd_mb_get_connect_timeout(void *instance, uint16_t channel,
                                  uint16_t client)
{
    return mb_get32(instance, nd_mbase_offset_connect_timeout()
                                  + ((uint32_t)channel * 2u + client) * 4u);
}

void nd_mb_set_connect_timeout(void *instance, uint16_t channel,
                               uint16_t client, int32_t value)
{
    mb_set32(instance, nd_mbase_offset_connect_timeout()
                           + ((uint32_t)channel * 2u + client) * 4u,
             value);
}

int32_t nd_mb_get_esam_connect_timeout(void *instance, uint16_t channel,
                                       uint16_t client)
{
    return mb_get32(instance, nd_mbase_offset_esam_connect_timeout()
                                  + ((uint32_t)channel * 2u + client) * 4u);
}

void nd_mb_set_esam_connect_timeout(void *instance, uint16_t channel,
                                    uint16_t client, int32_t value)
{
    mb_set32(instance, nd_mbase_offset_esam_connect_timeout()
                           + ((uint32_t)channel * 2u + client) * 4u,
             value);
}

int32_t nd_mb_get_connect_status(void *instance, uint16_t channel,
                                 uint16_t client)
{
    return mb_get8(instance, nd_mbase_offset_connect_status()
                                 + ((uint32_t)channel * 2u + client));
}

void nd_mb_set_connect_status(void *instance, uint16_t channel,
                              uint16_t client, int32_t value)
{
    mb_set8(instance, nd_mbase_offset_connect_status()
                          + ((uint32_t)channel * 2u + client),
            value);
}

int32_t nd_mb_get_connect_timeout_cnt(void *instance, uint16_t channel,
                                      uint16_t client)
{
    return mb_get32(instance, nd_mbase_offset_connect_timeout_cnt()
                                  + ((uint32_t)channel * 2u + client) * 4u);
}

void nd_mb_set_connect_timeout_cnt(void *instance, uint16_t channel,
                                   uint16_t client, int32_t value)
{
    mb_set32(instance, nd_mbase_offset_connect_timeout_cnt()
                           + ((uint32_t)channel * 2u + client) * 4u,
             value);
}

int32_t nd_mb_get_current_connect_channel(void *instance, uint16_t client)
{
    return mb_get8(instance, nd_mbase_offset_current_connect_channel() + client);
}

void nd_mb_set_current_connect_channel(void *instance, uint16_t client,
                                       int32_t value)
{
    mb_set8(instance, nd_mbase_offset_current_connect_channel() + client, value);
}

void nd_mb_set_clientaddr(void *instance, uint16_t channel, int32_t value)
{
    mb_set8(instance, nd_mbase_offset_clientaddr() + channel, value);
}

int32_t nd_mb_get_report_2015_state(void *instance, uint16_t channel)
{
    return mb_get32(instance,
                    nd_mbase_offset_report_2015state() + (uint32_t)channel * 4u);
}

void nd_mb_set_report_2015_state(void *instance, uint16_t channel,
                                 int32_t value)
{
    mb_set32(instance,
             nd_mbase_offset_report_2015state() + (uint32_t)channel * 4u, value);
}

int32_t nd_mb_get_active_report_retry_cnt(void *instance, uint16_t type)
{
    return mb_get8(instance, nd_mbase_offset_active_report_retry_cnt() + type);
}

void nd_mb_set_active_report_retry_cnt(void *instance, uint16_t type,
                                       int32_t value)
{
    mb_set8(instance, nd_mbase_offset_active_report_retry_cnt() + type, value);
}

int32_t nd_mb_get_active_report_retry_dly(void *instance, uint16_t type)
{
    return mb_get8(instance, nd_mbase_offset_active_report_retry_dly() + type);
}

void nd_mb_set_active_report_retry_dly(void *instance, uint16_t type,
                                       int32_t value)
{
    mb_set8(instance, nd_mbase_offset_active_report_retry_dly() + type, value);
}

void nd_mb_get_tsa(void *instance, uint8_t *buf, uint16_t length)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);

    if (m != NULL) {
        memcpy(buf, nd_mbase_tsa(m), length);
    }
}

void nd_mb_get_report_random_data(void *instance, uint8_t *buf,
                                  uint16_t length)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);

    if (m != NULL) {
        memcpy(buf, nd_mbase_report_random_data(m), length);
    }
}

void nd_mb_do_save_active_report_state(void *instance)
{
    nd_mb_save_active_report_state(instance);
}

void nd_mb_do_save_report_2015_state(void *instance)
{
    nd_mb_save_report_2015_state(instance);
}
