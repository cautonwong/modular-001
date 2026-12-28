#include "components/profiles/stategrid_single/include/freeze_data_port.h"

#include <string.h>

#include "components/protocol/dl698/nd698_types.h"
#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "domains/telemetry/events/event_id.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/tools/app_resource_tool/resource_tool.h"
#include "targets/metering/stategrid_single/protocol698/resource_map.h"

/* Every OAD the freeze module needs is built here, at the protocol boundary. */
static const uint32_t k_freeze_oad[6] = {
    0x50020200u, 0x50030200u, 0x50040200u,
    0x50060200u, 0x50050200u, 0x50000200u,
};
static const uint16_t k_freeze_record[6] = {
    MinuteFreeze1, HourFreeze, DayFreeze, MonthFreeze, BillFreeze,
    InstantFreeze,
};

static int freeze_record_info(void *ctx, nd_freeze_key_t key,
                              nd_freeze_record_info_t *out)
{
    struct record_storage_id_info_t info;
    uint8_t kind = key.kind;
    uint8_t scheme = key.scheme;

    if (out == NULL || kind >= 6u) {
        return -1;
    }
    uint32_t oad = k_freeze_oad[kind];
    if (kind == ND_FREEZE_MINUTE) {
        oad += (uint32_t)(scheme & 0x07u) << 13;
    }
    if (get_record_id_info(ctx, oad, &info) < 0) {
        return -1;
    }
    uint8_t on_flash = (uint8_t)(kind <= ND_FREEZE_MONTH);
    uint16_t record_id = (uint16_t)info.save_index;
    int ret = 0;
    out->save_index = info.save_index;
    out->sequence_index = info.sequence_index;
    out->capture_index = info.capture_index;
    out->depth_index = info.depth_index;
    out->on_flash = on_flash;
    if (kind == ND_FREEZE_MINUTE) {
        out->area_bytes = (uint32_t)MinuteFreeze_SECTION_SIZE * 4096u;
        out->default_depth = 0;
    } else {
        uint32_t addr = 0;
        out->area_bytes = 0;
        out->default_depth = 0;
        if (on_flash) {
            ret = supply_event_flash_2_info(ctx, record_id, &addr,
                                            &out->area_bytes,
                                            &out->default_depth);
        } else {
            ret = supply_event_info(ctx, record_id, &addr, &out->area_bytes,
                                    &out->default_depth);
        }
    }
    return ret < 0 ? -1 : 0;
}

static int freeze_capture_bytes(void *ctx, uint8_t scheme,
                                const uint8_t *capture, uint32_t *out)
{
    uint8_t tmpbuf[220];
    uint32_t offset = 5 + 5;

    if (capture == NULL || out == NULL) {
        return -1;
    }
    const uint8_t *p = capture + 1;
    for (uint8_t n = capture[0]; n != 0; n--, p += 4) {
        uint32_t obj = buf_to_uint32_msb((uint8_t *)p);
        if ((uint8_t)((obj >> 13) & 0x07) != scheme) {
            continue;
        }
        int16_t len = nd_size(ctx, tmpbuf, obj);
        if (len <= 0) {
            len = 1;
        } else {
            int ret = record_change_format(ctx, NULL, NULL, obj, 0,
                                           RFC_GET_STORE_LEN);
            if (ret >= 0) {
                len = (int16_t)ret;
            }
        }
        offset += (uint32_t)len;
    }
    *out = offset;
    return 0;
}

static int freeze_record_create(void *ctx, nd_freeze_key_t key,
                                const struct tm *when)
{
    uint8_t tmp[7];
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
        uint32_to_buf_msb(0x20210200, &payload[0]);
        payload[4] = 8;
        payload[5] = 0x1C; /* TYPE_date_time_s */
        rtc_format_change_from_tm((struct tm *)when, tmp);
        if (kind == ND_FREEZE_INSTANT) {
            tmp[0] = 0; /* instant freeze rounds the timestamp to the minute */
        }
        mem_swap_cpy(&payload[6], &tmp[0], 7);
        arg = payload;
    }
    (void)recv_record_process(ctx, record_id, arg);
    return 0;
}

static int freeze_last_sequence(void *ctx, uint8_t scheme, uint32_t *out)
{
    uint8_t buf[20];
    buf[2] = 0;
    buf[3] = 0;
    buf[4] = 0;
    buf[5] = 0;
    if (out == NULL) {
        return -1;
    }
    int ret = stategrid_dl698_read_record_data(
        ctx, buf, 0x50020200u,
        0x20230200u + ((uint32_t)(scheme & 0x07u) << 13), 1, sizeof(buf));
    if (ret <= 0) {
        return -1;
    }
    *out = buf_to_uint32_msb(buf + 1 + CIRCULAR_OFFSET_SEQUENCE);
    return 0;
}

static int freeze_time_change_markers(void *ctx, uint32_t *before_seconds,
                                      uint32_t *after_seconds)
{
    uint8_t buffer[7];
    uint32_t *out[2] = {before_seconds, after_seconds};

    if (before_seconds == NULL || after_seconds == NULL) {
        return -1;
    }
    uint32_t base = ((uint32_t)(DEV_EEPROM) << 24) +
                    ((uint32_t)mbase_block_parameter << 16) + BeforSetT_Time;
    for (uint8_t i = 0; i < 2; i++) {
        if (nd_get_index_port(ctx, base + i, buffer, sizeof(buffer)) < 0) {
            return -1;
        }
        *out[i] = dt_buf_to_second(buffer);
    }
    return 0;
}

static const nd_freeze_data_port_t freeze_data_table = {
    .record_info = freeze_record_info,
    .capture_bytes = freeze_capture_bytes,
    .record_create = freeze_record_create,
    .last_sequence = freeze_last_sequence,
    .time_change_markers = freeze_time_change_markers,
};

const nd_freeze_data_port_t *nd_freeze_data_port(void)
{
    return &freeze_data_table;
}
