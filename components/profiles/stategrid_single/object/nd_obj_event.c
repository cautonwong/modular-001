#include <string.h>

#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/profiles/stategrid_single/include/dl698_report_port.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/object/nd_obj_record.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

/* Event family, GET side: legacy GET_3_Event. The generated switch picks the
 * row by OI/attribute/index; this file reproduces the legacy class split
 * (class 24 for OI 0x3000..0x3008/0x300B, class 8 for OI 0x3320, class 7
 * otherwise), the whole-OAD shortcuts and the exact wire bytes. Record
 * addresses come from nd_obj_record; event_oad_list and get_event_para_pack
 * moved here from mapper_698.c. SET/ACTION are the later OAD size/encode
 * slice and are not here. */

#define EVENT_CAPTURE_READ 200
#define EVENT_3320_STORAGE_READ 241
#define EVENT_TIME_BYTES 8

/* Event OADs reported by 0x3320 attribute 3, moved from mapper_698.c. The
 * 0xFF000000 entry is the 645 self-extension event and never reports. */
static const uint32_t event_oad_list[] = {
    0x30050700, 0x30110200, 0x30120200, 0x30130200, 0x30150200, 0x30160200,
    0x30170200, 0x30180200, 0x30190200, 0x301A0200, 0x301B0200, 0x301F0200,
    0x30200200, 0x30210200, 0x30220200, 0x30260200, 0x302B0200, 0x302C0200,
    0x302E0200, 0x302F0200, 0x303C0200, 0x30400200, 0xFF310000,
};
#define EVENT_OAD_COUNT (sizeof(event_oad_list) / sizeof(event_oad_list[0]))

static uint32_t event_parameter_addr(uint16_t id)
{
    return ((uint32_t)RES_DEV_EEPROM << 24)
           | ((uint32_t)mbase_block_parameter << 16) | id;
}

static int event_fits(const nd_dl698_object_rsp_t *rsp, uint32_t need)
{
    return (uint32_t)rsp->capacity >= need;
}

static int event_name(const nd_dl698_object_rsp_t *rsp, uint16_t oi)
{
    if (!event_fits(rsp, 4)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    return (int)stategrid_698_logic_name(rsp->data, oi);
}

static int event_bool(nd_dl698_object_rsp_t *rsp, uint8_t index)
{
    if (index != 0) {
        return -DAR_OBJECT_UNDEF;
    }
    if (!event_fits(rsp, 2)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    rsp->data[0] = TYPE_bool;
    rsp->data[1] = 1;
    return 2;
}

/* Raw report flag (mode 0) or mode (mode 1). 0xFF means the OI has no record
 * row, as get_record_id_info's failure did. */
static uint8_t event_report_flag_mode(void *ctx, uint32_t oad, uint8_t mode)
{
    nd_obj_record_addr_t addr;
    uint8_t value = 0;
    uint32_t id;

    if ((nd_obj_record_find(oad) == NULL)
        || (nd_obj_record_resolve(oad, &addr) < 0)) {
        return 0xFF;
    }
    id = (mode != 0) ? addr.report_mode : addr.report_flag;
    if (id == 0) {
        return 0;
    }
    nd_get_index_port(stategrid_resource_port(ctx), id, &value, 1);
    return value;
}

static int event_report_value(void *ctx, nd_dl698_object_rsp_t *rsp,
                              uint32_t oad, uint8_t index, uint8_t mode)
{
    uint8_t value;

    if (index != 0) {
        return -DAR_OTHERS_ERROR;
    }
    value = event_report_flag_mode(ctx, oad, mode);
    if (value == 0xFF) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (!event_fits(rsp, 2)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    rsp->data[0] = TYPE_enum;
    rsp->data[1] = value;
    return 2;
}

static int event_objects(void *ctx, nd_dl698_object_rsp_t *rsp, uint32_t oad,
                         uint8_t index)
{
    const nd_obj_record_t *record;
    nd_obj_record_addr_t addr;
    uint8_t capture[EVENT_CAPTURE_READ];
    uint8_t *p = rsp->data;
    uint8_t num, maxnum, i;

    if (index != 0) {
        return -DAR_OBJECT_UNDEF;
    }
    record = nd_obj_record_find(oad);
    if ((record == NULL) || (nd_obj_record_resolve(oad, &addr) < 0)) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    maxnum = (uint8_t)((record->capture_len - 1) / 4);
    nd_get_index_port(stategrid_resource_port(ctx), addr.capture, capture,
                      sizeof(capture));
    num = capture[0];
    if (!event_fits(rsp, (uint32_t)(2 + num * 5))) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_array;
    if (num > maxnum) {
        return -DAR_OTHERS_ERROR;
    }
    *p++ = num;
    for (i = 0; i < num; i++) {
        *p++ = TYPE_OAD;
        memcpy(p, &capture[1 + i * 4], 4);
        p += 4;
    }
    return (int)(p - rsp->data);
}

static void event_log_count(void *ctx, uint32_t save, uint16_t *valid)
{
    void *port = stategrid_resource_port(ctx);
    struct circular_info_t info = { 0 };
    uint8_t temp[1];

    info.start_mark = 0;
    info.end_mark = 0xFFFFFFFFu;
    info.mode = 0;
    nd_log_output_port(port, save, temp, 1, &info);
    *valid = info.valid_num;
}

static int event_current_number(void *ctx, nd_dl698_object_rsp_t *rsp,
                                uint32_t oad, uint8_t index)
{
    const nd_obj_record_t *record = nd_obj_record_find(oad);
    nd_obj_record_addr_t addr;
    uint16_t valid = 0;
    uint8_t *p = rsp->data;

    if (index != 0) {
        return -DAR_OBJECT_UNDEF;
    }
    if ((record == NULL) || (nd_obj_record_resolve(oad, &addr) < 0)) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (!event_fits(rsp, 3)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    event_log_count(ctx, addr.save, &valid);
    *p++ = TYPE_long_unsigned;
    p += uint16_to_buf_msb(valid, p);
    return (int)(p - rsp->data);
}

static int event_current_number_ic24(void *ctx, nd_dl698_object_rsp_t *rsp,
                                     uint32_t oad, uint8_t index)
{
    const nd_obj_record_t *record = nd_obj_record_find(oad);
    nd_obj_record_addr_t addr;
    uint16_t valid = 0;
    uint8_t *p = rsp->data;

    if ((record == NULL) || (nd_obj_record_resolve(oad, &addr) < 0)) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (index > 4) {
        return -DAR_OBJECT_UNDEF;
    }
    if (index == 0) {
        if (!event_fits(rsp, 8)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_structure;
        *p++ = 4;
        *p++ = 0;
        event_log_count(ctx, addr.save, &valid);
        *p++ = TYPE_long_unsigned;
        p += uint16_to_buf_msb(valid, p);
        *p++ = 0;
        *p++ = 0;
        return (int)(p - rsp->data);
    }
    if (index != 2) {
        if (!event_fits(rsp, 1)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = 0;
        return 1;
    }
    if (!event_fits(rsp, 3)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    event_log_count(ctx, addr.save, &valid);
    *p++ = TYPE_long_unsigned;
    p += uint16_to_buf_msb(valid, p);
    return (int)(p - rsp->data);
}

static int event_max_number(const nd_dl698_object_rsp_t *rsp, uint32_t oad,
                            uint8_t index)
{
    uint16_t oi = get_OAD_OI(oad);
    uint16_t max_num = 10;
    uint8_t *p = rsp->data;

    if (index != 0) {
        return -DAR_OBJECT_UNDEF;
    }
    if ((oi == 0x3011) || (oi == 0x303C)) {
        max_num = 100;
    } else if (oi == 0x3026) {
        max_num = 2;
    }
    if (!event_fits(rsp, 3)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_long_unsigned;
    p += uint16_to_buf_msb(max_num, p);
    return (int)(p - rsp->data);
}

/* The legacy get_event_para_pack, moved from mapper_698.c. The entries point
 * at the meter-base parameters; the caller swaps them to wire order. */
static int event_para_pack(void *ctx, uint32_t oad,
                           struct event_para_pack_t *pack)
{
    switch (get_OAD_OI(oad)) {
    case 0x3005: {
        struct para_698_tag_t para[2] = {
            { TYPE_double_long,
              (uint8_t *)&nd_mbase_OverCurrent_threshold(nd_mb_mbase(ctx)), 4 },
            { TYPE_unsigned,
              (uint8_t *)&nd_mbase_OverCurrent_duration_para(nd_mb_mbase(ctx)), 1 },
        };
        memcpy(pack->event_para, para, sizeof(para));
        pack->para_num = 2;
        return 1;
    }
    case 0x3011: {
        struct para_698_tag_t para[1] = {
            { TYPE_unsigned,
              (uint8_t *)&nd_mbase_PowerOffS_duration_para(nd_mb_mbase(ctx)), 1 },
        };
        memcpy(pack->event_para, para, sizeof(para));
        pack->para_num = 1;
        return 1;
    }
    case 0x302F: {
        struct para_698_tag_t para[1] = {
            { TYPE_unsigned,
              (uint8_t *)&nd_mbase_EmuErrS_duration_para(nd_mb_mbase(ctx)), 1 },
        };
        memcpy(pack->event_para, para, sizeof(para));
        pack->para_num = 1;
        return 1;
    }
    case 0x3040: {
        struct para_698_tag_t para[3] = {
            { TYPE_double_long,
              (uint8_t *)&nd_mbase_ZeroLineErrS_Current_threshold(nd_mb_mbase(ctx)), 4 },
            { TYPE_long_unsigned,
              (uint8_t *)&nd_mbase_ZeroLineErrS_rate_threshold(nd_mb_mbase(ctx)), 2 },
            { TYPE_unsigned,
              (uint8_t *)&nd_mbase_ZeroLineErrS_duration_para(nd_mb_mbase(ctx)), 1 },
        };
        memcpy(pack->event_para, para, sizeof(para));
        pack->para_num = 3;
        return 1;
    }
    default:
        return -1;
    }
}

static int event_params(void *ctx, nd_dl698_object_rsp_t *rsp, uint32_t oad,
                        uint8_t index)
{
    struct event_para_pack_t pack;
    uint8_t *p = rsp->data;
    uint32_t need;
    uint8_t count, i;

    memset(&pack, 0, sizeof(pack));
    if (event_para_pack(ctx, oad, &pack) < 0) {
        return -DAR_OBJECT_UNDEF;
    }
    count = pack.para_num;
    if (index > count) {
        return -DAR_OBJECT_UNDEF;
    }
    need = (index == 0) ? 2u : 1u;
    if (index == 0) {
        for (i = 0; i < count; i++) {
            need += 1u + pack.event_para[i].datalen;
        }
    } else {
        need += pack.event_para[index - 1].datalen;
    }
    if (!event_fits(rsp, need)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (index == 0) {
        *p++ = TYPE_structure;
        *p++ = count;
        for (i = 0; i < count; i++) {
            *p++ = pack.event_para[i].tag;
            mem_swap_cpy(p, pack.event_para[i].ctrlblock_para,
                         pack.event_para[i].datalen);
            p += pack.event_para[i].datalen;
        }
    } else {
        i = (uint8_t)(index - 1);
        *p++ = pack.event_para[i].tag;
        mem_swap_cpy(p, pack.event_para[i].ctrlblock_para,
                     pack.event_para[i].datalen);
        p += pack.event_para[i].datalen;
    }
    return (int)(p - rsp->data);
}

static int event_current_value(void *ctx, nd_dl698_object_rsp_t *rsp,
                               uint32_t oad, uint8_t index)
{
    const nd_obj_record_t *record = nd_obj_record_find(oad);
    nd_obj_record_addr_t addr;
    uint32_t sequence;
    uint32_t *acc;
    uint8_t *p = rsp->data;

    if ((record == NULL) || (nd_obj_record_resolve(oad, &addr) < 0)) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (get_OAD_OI(oad) == 0x3023) {
        return -DAR_OTHERS_ERROR;
    }
    if (index > 1) {
        return -DAR_OTHERS_ERROR;
    }
    if (!event_fits(rsp, (index == 0) ? 17u : 15u)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (index == 0) {
        *p++ = TYPE_array;
        *p++ = 1;
    }
    *p++ = TYPE_structure;
    *p++ = 2;
    *p++ = 0;
    *p++ = TYPE_structure;
    *p++ = 2;
    nd_get_index_port(stategrid_resource_port(ctx), addr.seq,
                      (uint8_t *)&sequence, sizeof(sequence));
    *p++ = TYPE_double_long_unsigned;
    p += uint32_to_buf_msb(sequence, p);
    *p++ = TYPE_double_long_unsigned;
    acc = nd_obj_record_acc_time(ctx, record);
    p += uint32_to_buf_msb((acc != NULL) ? *acc : 0u, p);
    return (int)(p - rsp->data);
}

/* One class-24 current-value element: structure 2 {sequence, acc_time}. */
static int event_element_ic24(void *ctx, uint8_t *p, uint32_t oad)
{
    const nd_obj_record_t *record = nd_obj_record_find(oad);
    nd_obj_record_addr_t addr;
    uint32_t sequence;
    uint32_t *acc;
    uint8_t *start = p;

    if ((record == NULL) || (nd_obj_record_resolve(oad, &addr) < 0)) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    *p++ = TYPE_structure;
    *p++ = 2;
    nd_get_index_port(stategrid_resource_port(ctx), addr.seq,
                      (uint8_t *)&sequence, sizeof(sequence));
    *p++ = TYPE_double_long_unsigned;
    p += uint32_to_buf_msb(sequence, p);
    *p++ = TYPE_double_long_unsigned;
    acc = nd_obj_record_acc_time(ctx, record);
    p += uint32_to_buf_msb((acc != NULL) ? *acc : 0u, p);
    return (int)(p - start);
}

static int event_current_value_ic24(void *ctx, nd_dl698_object_rsp_t *rsp,
                                    uint32_t oad, uint8_t index)
{
    uint8_t *p = rsp->data;
    uint32_t target = oad;
    int n;

    if (index > 4) {
        return -DAR_OTHERS_ERROR;
    }
    if (index == 0) {
        if (!event_fits(rsp, 17)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_array;
        *p++ = 4;
        *p++ = 0;
        n = event_element_ic24(ctx, p, target);
        if (n < 0) {
            return n;
        }
        p += n;
        *p++ = 0;
        *p++ = 0;
        return (int)(p - rsp->data);
    }
    if (index == 2) {
        if (!event_fits(rsp, 12)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        target += (uint32_t)2 << 13;
        n = event_element_ic24(ctx, p, target);
        if (n < 0) {
            return n;
        }
        return n;
    }
    if (!event_fits(rsp, 1)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = 0;
    return 1;
}

static void event_put_datetime(uint8_t *p, uint32_t seconds)
{
    struct tm time;

    p[0] = TYPE_date_time_s;
    rtc_localtime(seconds, &time);
    p[1] = (uint8_t)((time.tm_year + 1900) >> 8);
    p[2] = (uint8_t)(time.tm_year + 1900);
    p[3] = (uint8_t)(time.tm_mon + 1);
    p[4] = (uint8_t)time.tm_mday;
    p[5] = (uint8_t)time.tm_hour;
    p[6] = (uint8_t)time.tm_min;
    p[7] = (uint8_t)time.tm_sec;
}

/* The last two record time pairs: start plus the last finished end, falling
 * back to the previous record when the last end is 0xFFFFFFFF. */
static int event_append_times(void *ctx, uint8_t *p, uint32_t oad)
{
    void *port = stategrid_resource_port(ctx);
    nd_obj_record_addr_t addr;
    struct circular_info_t info = { 0 };
    uint8_t temp[EVENT_CAPTURE_READ];
    uint8_t times[2][EVENT_TIME_BYTES];
    uint8_t *start = p;
    uint32_t start_t, end_t;
    int i;

    if (nd_obj_record_resolve(oad, &addr) < 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    info.start_mark = 0;
    info.end_mark = 0xFFFFFFFFu;
    info.mode = 0;
    nd_log_output_port(port, addr.save, temp, 1, &info);
    memset(times, 0xFF, sizeof(times));
    p[0] = TYPE_date_time_s;
    if (info.valid_num > 0) {
        info.curr_num = (uint16_t)(info.valid_num - 1);
        nd_log_output_port(port, addr.save, temp, sizeof(temp), &info);
        start_t = buf_to_uint32_msb(&temp[6]);
        end_t = buf_to_uint32_msb(&temp[11]);
        event_put_datetime(p, start_t);
        memcpy(times[0], p, EVENT_TIME_BYTES);
        if (end_t == 0xFFFFFFFFu) {
            if (info.valid_num > 1) {
                info.curr_num = (uint16_t)(info.valid_num - 2);
                if (nd_log_output_port(port, addr.save, temp, sizeof(temp),
                                       &info) >= 0) {
                    end_t = buf_to_uint32_msb(&temp[11]);
                    if (end_t != 0xFFFFFFFFu) {
                        event_put_datetime(p, end_t);
                        memcpy(times[1], p, EVENT_TIME_BYTES);
                    }
                }
            }
        } else {
            event_put_datetime(p, end_t);
            memcpy(times[1], p, EVENT_TIME_BYTES);
        }
    }
    for (i = 0; i < 2; i++) {
        if (times[i][0] == TYPE_date_time_s) {
            memcpy(p, times[i], EVENT_TIME_BYTES);
            p += EVENT_TIME_BYTES;
        } else {
            *p++ = 0;
        }
    }
    return (int)(p - start);
}

static int event_time_status(void *ctx, nd_dl698_object_rsp_t *rsp,
                             uint32_t oad, uint8_t index)
{
    uint8_t *p = rsp->data;
    int n;

    if (get_OAD_OI(oad) == 0x3023) {
        return 0;
    }
    if (index > 1) {
        return -DAR_OTHERS_ERROR;
    }
    if (!event_fits(rsp, (index == 0) ? 23u : 21u)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (index == 0) {
        *p++ = TYPE_array;
        *p++ = 1;
    }
    *p++ = TYPE_structure;
    *p++ = 2;
    *p++ = 0;
    *p++ = TYPE_structure;
    *p++ = 2;
    n = event_append_times(ctx, p, oad);
    if (n < 0) {
        return n;
    }
    p += n;
    return (int)(p - rsp->data);
}

static int event_time_status_ic24(void *ctx, nd_dl698_object_rsp_t *rsp,
                                  uint32_t oad, uint8_t index)
{
    uint8_t *p = rsp->data;
    int n;

    if (index > 4) {
        return -DAR_OTHERS_ERROR;
    }
    if (index == 0) {
        if (!event_fits(rsp, 23)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_array;
        *p++ = 4;
        *p++ = 0;
        *p++ = TYPE_structure;
        *p++ = 2;
        n = event_append_times(ctx, p, oad);
        if (n < 0) {
            return n;
        }
        p += n;
        *p++ = 0;
        *p++ = 0;
        return (int)(p - rsp->data);
    }
    if (index == 2) {
        /* The legacy index 2 recursed with the same index until the stack
         * overflowed; the replacement refuses instead. */
        return -DAR_OTHERS_ERROR;
    }
    if (!event_fits(rsp, 1)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = 0;
    return 1;
}

static int event_3320_storage(void *ctx, nd_dl698_object_rsp_t *rsp,
                              const nd_dl698_object_req_t *req)
{
    stategrid_context_t *context = (stategrid_context_t *)ctx;
    nd_dl698_report_ctx_t *report =
        (context != NULL) ? nd_sg_profile_report_ctx(context) : NULL;
    uint8_t storage[EVENT_3320_STORAGE_READ] = { 0 };
    uint8_t *p = rsp->data;
    uint8_t *tmp = storage;
    uint8_t count, index = (uint8_t)req->oad;
    uint8_t i;

    if ((report == NULL)
        || (dl698_report_port()->storage(report, ND_DL698_REPORT_STORAGE_READ,
                                         (uint16_t)req->channel, storage,
                                         EVENT_3320_STORAGE_READ) != 0)) {
        return -DAR_OTHERS_ERROR;
    }
    count = *tmp++;
    if (((count * 4 + 1) > EVENT_3320_STORAGE_READ) || (index > count)) {
        return -DAR_OTHERS_ERROR;
    }
    if (index == 0) {
        if (!event_fits(rsp, (uint32_t)(2 + count * 5))) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_array;
        *p++ = count;
        for (i = 0; i < count; i++) {
            *p++ = TYPE_OAD;
            mem_swap_cpy(p, tmp, 4);
            p += 4;
            tmp += 4;
        }
    } else {
        if (!event_fits(rsp, 5)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        tmp += (index - 1) * 4;
        *p++ = TYPE_OAD;
        mem_swap_cpy(p, tmp, 4);
        p += 4;
    }
    return (int)(p - rsp->data);
}

static int event_3320_list(void *ctx, nd_dl698_object_rsp_t *rsp,
                           const nd_dl698_object_req_t *req)
{
    uint8_t *p = rsp->data;
    unsigned int i;

    if ((uint8_t)req->oad != 0) {
        return -DAR_OTHERS_ERROR;
    }
    if (!event_fits(rsp, 2)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_array;
    *p++ = 0;
    for (i = 0; i < EVENT_OAD_COUNT; i++) {
        uint32_t oad = event_oad_list[i];
        uint8_t flag;

        if ((oad & 0xFF000000u) == 0xFF000000u) {
            continue;
        }
        flag = event_report_flag_mode(ctx, oad, 0);
        if ((flag & 0x03) == 0) {
            continue;
        }
        if (!event_fits(rsp, (uint32_t)(p - rsp->data) + 4)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_OI;
        p += uint16_to_buf_msb(get_OAD_OI(oad), p);
        rsp->data[1] = (uint8_t)(rsp->data[1] + 1u);
    }
    return (int)(p - rsp->data);
}

int nd_obj_get_event(void *ctx, const nd_obj_row_t *row,
                     const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp)
{
    void *port;
    uint16_t oi = get_OAD_OI(req->oad);
    uint8_t index = (uint8_t)req->oad;

    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    port = stategrid_resource_port(ctx);

    switch (req->oad) {
    case 0x33000200u:
        if (!event_fits(rsp, 1)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        rsp->data[0] = TYPE_null;
        return 1;
    case 0x33020206u:
        if (!event_fits(rsp, 52)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        nd_get_index_port(port, event_parameter_addr(MeterWr_List),
                          rsp->data, 52);
        return 52;
    case 0x330C0206u:
        if (!event_fits(rsp, 7)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        nd_get_index_port(port, event_parameter_addr(EventClr_List),
                          rsp->data, 7);
        return 7;
    case 0x33140206u:
        if (!event_fits(rsp, 5)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        nd_get_index_port(port, event_parameter_addr(Set_DayTab_Oad),
                          rsp->data, 5);
        return 5;
    case 0x33140207u:
        if (!event_fits(rsp, 114)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        if ((nd_get_index_port(port, event_parameter_addr(BeforSet_DayTab),
                               rsp->data, 114) < 0)
            || (rsp->data[1] > 14) || (rsp->data[0] != TYPE_array)) {
            rsp->data[0] = 0;
        }
        return 114;
    case 0x33150206u:
        if (!event_fits(rsp, 5)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        nd_get_index_port(port, event_parameter_addr(Set_Holiday_Oad),
                          rsp->data, 5);
        return 5;
    case 0x33150207u:
        if (!event_fits(rsp, 10)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        if ((nd_get_index_port(port, event_parameter_addr(BeforSet_Holiday),
                               rsp->data, 10) < 0)
            || (rsp->data[0] != TYPE_structure)) {
            rsp->data[0] = 0;
        }
        return 10;
    default:
        break;
    }

    if (((oi >= 0x3000u) && (oi <= 0x3008u)) || (oi == 0x300Bu)) {
        if (nd_obj_record_find(req->oad) == NULL) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        switch (row->attr) {
        case 0x01:
            return event_name(rsp, oi);
        case 0x02:
            return event_objects(ctx, rsp, req->oad, index);
        case 0x03:
            return event_current_number_ic24(ctx, rsp, req->oad, index);
        case 0x04:
            return event_max_number(rsp, req->oad, index);
        case 0x05:
            return event_params(ctx, rsp, req->oad, index);
        case 0x07:
            return -DAR_RW_REJECT;
        case 0x0A:
            return event_current_value_ic24(ctx, rsp, req->oad, index);
        case 0x0B:
            return event_report_value(ctx, rsp, req->oad, index, 0);
        case 0x0C:
            return event_bool(rsp, index);
        case 0x0E:
            return event_time_status_ic24(ctx, rsp, req->oad, index);
        case 0x0F:
            return event_report_value(ctx, rsp, req->oad, index, 1);
        default:
            return -DAR_OBJECT_NOT_EXIST;
        }
    }

    if (oi == 0x3320u) {
        switch (row->attr) {
        case 0x01:
            return event_name(rsp, oi);
        case 0x02:
            return event_3320_storage(ctx, rsp, req);
        case 0x03:
            return event_3320_list(ctx, rsp, req);
        default:
            return -DAR_OBJECT_NOT_EXIST;
        }
    }

    switch (row->attr) {
    case 0x01:
        if (nd_obj_record_find(req->oad) == NULL) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        return event_name(rsp, oi);
    case 0x02:
        if (nd_obj_record_find(req->oad) == NULL) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        return -DAR_RW_REJECT;
    case 0x03:
        return event_objects(ctx, rsp, req->oad, index);
    case 0x04:
        return event_current_number(ctx, rsp, req->oad, index);
    case 0x05:
        if (nd_obj_record_find(req->oad) == NULL) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        return event_max_number(rsp, req->oad, index);
    case 0x06:
        return event_params(ctx, rsp, req->oad, index);
    case 0x07:
        return event_current_value(ctx, rsp, req->oad, index);
    case 0x08:
        return event_report_value(ctx, rsp, req->oad, index, 0);
    case 0x09:
        return event_bool(rsp, index);
    case 0x0A:
        if (nd_obj_record_find(req->oad) == NULL) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        return event_time_status(ctx, rsp, req->oad, index);
    case 0x0B:
        return event_report_value(ctx, rsp, req->oad, index, 1);
    case 0x1D:
        return -DAR_OBJECT_NOT_EXIST;
    default:
        return -DAR_OBJECT_NOT_EXIST;
    }
}
