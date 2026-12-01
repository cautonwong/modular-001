#include "targets/stategrid_meter/app/freeze/freeze_data_port.h"

#include <string.h>

#include "components/protocol/dl698/fr_698.h"
#include "components/core/ports/resource_access.h"
#include "components/core/types/utils.h"
#include "domain/events/event_id.h"
#include "targets/stategrid_meter/app/dl698_record_port.h"
#include "targets/stategrid_meter/app/events/gs_record.h"
#include "targets/stategrid_meter/app/port.h"
#include "targets/stategrid_meter/app/resource_blocks.h"
#include "targets/stategrid_meter/app/stategrid_context.h"
#include "targets/stategrid_meter/tools/app_resource_tool/resource_tool.h"
#include "targets/stategrid_meter/mapper_698/resource_map.h"

/* Every OAD the freeze module needs is built here, at the protocol boundary. */
static uint32_t freeze_oad(nd_freeze_key_t key)
{
    switch (key.kind) {
    case ND_FREEZE_MINUTE:
        return 0x50020200u + ((uint32_t)(key.scheme & 0x07u) << 13);
    case ND_FREEZE_HOUR:
        return 0x50030200u;
    case ND_FREEZE_DAY:
        return 0x50040200u;
    case ND_FREEZE_MONTH:
        return 0x50060200u;
    case ND_FREEZE_BILL:
        return 0x50050200u;
    case ND_FREEZE_INSTANT:
        return 0x50000200u;
    default:
        return 0;
    }
}

static uint16_t freeze_record_id(nd_freeze_key_t key)
{
    switch (key.kind) {
    case ND_FREEZE_MINUTE:
        return (uint16_t)(MinuteFreeze1 + (key.scheme & 0x07u));
    case ND_FREEZE_HOUR:
        return HourFreeze;
    case ND_FREEZE_DAY:
        return DayFreeze;
    case ND_FREEZE_MONTH:
        return MonthFreeze;
    case ND_FREEZE_BILL:
        return BillFreeze;
    case ND_FREEZE_INSTANT:
        return InstantFreeze;
    default:
        return 0;
    }
}

static int freeze_record_info(void *ctx, nd_freeze_key_t key,
                              nd_freeze_record_info_t *out)
{
    struct record_storage_id_info_t info;
    uint32_t addr = 0, size = 0, depth = 0;
    uint32_t oad = freeze_oad(key);
    uint16_t record_id;
    int ret;

    if (oad == 0 || out == NULL) {
        return -1;
    }
    ret = get_record_id_info(ctx, oad, &info);
    if (ret < 0) {
        return -1;
    }
    record_id = (uint16_t)info.save_index;

    memset(out, 0, sizeof(*out));
    out->save_index = info.save_index;
    out->sequence_index = info.sequence_index;
    out->capture_index = info.capture_index;
    out->depth_index = info.depth_index;

    switch (key.kind) {
    case ND_FREEZE_MINUTE:
        out->area_bytes = (uint32_t)MinuteFreeze_SECTION_SIZE * 4096u;
        out->default_depth = 0;
        out->on_flash = 1;
        return 0;
    case ND_FREEZE_HOUR:
    case ND_FREEZE_DAY:
    case ND_FREEZE_MONTH:
        ret = supply_event_flash_2_info(ctx, record_id, &addr, &size, &depth);
        out->area_bytes = size;
        out->default_depth = depth;
        out->on_flash = 1;
        break;
    default:
        ret = supply_event_info(ctx, record_id, &addr, &size, &depth);
        out->area_bytes = size;
        out->default_depth = depth;
        out->on_flash = 0;
        break;
    }
    return ret < 0 ? -1 : 0;
}

static int freeze_capture_bytes(void *ctx, uint8_t scheme,
                                const uint8_t *capture, uint32_t *out)
{
    uint8_t obj_num;
    uint8_t tmpbuf[220] = {0};
    uint32_t k;
    uint32_t offset = 5 + 5;
    int16_t single_len;
    int ret;

    if (capture == NULL || out == NULL) {
        return -1;
    }
    obj_num = capture[0];
    for (k = 0; k < obj_num; k++) {
        uint32_t obj = buf_to_uint32_msb((uint8_t *)&capture[4 * k + 1]);

        if ((uint8_t)((obj >> 13) & 0x07) != scheme) {
            continue;
        }
        single_len = nd_size(ctx, tmpbuf, obj);
        if (single_len > 0) {
            ret = record_change_format(ctx, NULL, NULL, obj, 0,
                                       RFC_GET_STORE_LEN);
            if (ret >= 0) {
                single_len = (int16_t)ret;
            }
        } else {
            single_len = 1;
        }
        offset += (uint32_t)single_len;
    }
    *out = offset;
    return 0;
}

static int freeze_record_create(void *ctx, nd_freeze_key_t key,
                                const struct tm *when)
{
    uint8_t tmp[10] = {0};
    uint8_t payload[20] = {0};
    uint16_t record_id = freeze_record_id(key);

    if (record_id == 0) {
        return -1;
    }
    if (when == NULL) {
        (void)recv_record_process(ctx, record_id, NULL);
        return 0;
    }

    uint32_to_buf_msb(0x20210200, &payload[0]);
    payload[4] = 8;
    payload[5] = 0x1C; /* TYPE_date_time_s */
    rtc_format_change_from_tm((struct tm *)when, tmp);
    if (key.kind == ND_FREEZE_INSTANT) {
        tmp[0] = 0; /* instant freeze rounds the timestamp to the minute */
    }
    mem_swap_cpy(&payload[6], &tmp[0], 7);
    (void)recv_record_process(ctx, record_id, payload);
    return 0;
}

static int freeze_last_sequence(void *ctx, uint8_t scheme, uint32_t *out)
{
    uint8_t buf[20] = {0};
    int ret;

    if (out == NULL) {
        return -1;
    }
    ret = read_record_data_form_698_protocol(
        ctx, buf, 0x50020200u,
        0x20230200u + ((uint32_t)(scheme & 0x07u) << 13), 1, sizeof(buf),
        (struct context_698_t *)stategrid_dl698_plc_ctx(ctx));
    if (ret <= 0) {
        return -1;
    }
    *out = buf_to_uint32_msb(buf + 1 + CIRCULAR_OFFSET_SEQUENCE);
    return 0;
}

static int freeze_time_change_markers(void *ctx, uint32_t *before_seconds,
                                      uint32_t *after_seconds)
{
    const nd_resource_port_t *port =
        stategrid_resource_port((const stategrid_context_t *)ctx);
    uint8_t buffer[7];
    uint32_t addr;
    int ret;

    if (before_seconds == NULL || after_seconds == NULL) {
        return -1;
    }
    addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16)
            + BeforSetT_Time);
    ret = nd_get_index_port(port, addr, buffer, sizeof(buffer));
    if (ret < 0) {
        return -1;
    }
    *before_seconds = dt_buf_to_second(buffer);

    addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16)
            + AfterSetT_Time);
    ret = nd_get_index_port(port, addr, buffer, sizeof(buffer));
    if (ret < 0) {
        return -1;
    }
    *after_seconds = dt_buf_to_second(buffer);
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
