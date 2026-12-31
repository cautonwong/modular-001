#include <stddef.h>
#include <string.h>
#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/profiles/stategrid_single/include/dl698_report_port.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/object/nd_obj_record.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

#define EVENT_CAPTURE_READ 200u
#define EVENT_3320_STORAGE_READ 241u
#define EVENT_TIME_BYTES 8u

#include "nd_obj_event_oad_list.inc"
#define EVENT_OAD_COUNT (sizeof(event_oad_list) / sizeof(event_oad_list[0]))
void nd_obj_put_tm(uint8_t *p, const struct tm *t);

static int event_fits(const nd_dl698_object_rsp_t *rsp, uint32_t need)
{
    return (uint32_t)rsp->capacity >= need;
}

static int event_record_addr(uint32_t oad, const nd_obj_record_t **record,
                             nd_obj_record_addr_t *addr)
{
    const nd_obj_record_t *r = nd_obj_record_find(oad);
    if (record != NULL) {
        *record = r;
    }
    return (r == NULL || nd_obj_record_resolve(oad, addr) < 0) ? -1 : 0;
}

static int event_put_tagged_u8(nd_dl698_object_rsp_t *rsp, uint8_t tag,
                               uint8_t val)
{
    if (!event_fits(rsp, 2u)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    rsp->data[0] = tag;
    rsp->data[1] = val;
    return 2;
}

static uint8_t event_report_flag_mode(void *ctx, uint32_t oad, uint8_t mode)
{
    nd_obj_record_addr_t addr;
    uint8_t value = 0u;
    if (nd_obj_record_resolve(oad, &addr) < 0) {
        return 0xFFu;
    }
    uint32_t id = mode ? addr.report_mode : addr.report_flag;
    if (id != 0u) {
        sg_param_read(stategrid_resource_port(ctx), (uint16_t)id, &value, 1u);
    }
    return value;
}

static __attribute__((noinline)) int event_put_null(nd_dl698_object_rsp_t *rsp)
{
    if (!event_fits(rsp, 1u)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    rsp->data[0] = 0u;
    return 1;
}

static uint8_t *event_put_u16(uint8_t *p, uint16_t v)
{
    *p++ = TYPE_long_unsigned;
    return p + uint16_to_buf_msb(v, p);
}

static uint8_t *event_put_u32(uint8_t *p, uint32_t v)
{
    *p++ = TYPE_double_long_unsigned;
    return p + uint32_to_buf_msb(v, p);
}

static int event_oad_array(nd_dl698_object_rsp_t *rsp, const uint8_t *src,
                           uint8_t count, uint8_t index, uint8_t swap)
{
    uint8_t *p = rsp->data;
    if (!event_fits(rsp, (index == 0u) ? (uint32_t)(2u + count * 5u) : 5u)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (index == 0u) {
        *p++ = TYPE_array;
        *p++ = count;
    } else {
        src += (index - 1u) * 4u;
        count = 1u;
    }
    for (uint8_t i = 0u; i < count; i++, src += 4u) {
        *p++ = TYPE_OAD;
        if (swap) {
            mem_swap_cpy(p, (uint8_t *)(uintptr_t)src, 4u);
        } else {
            memcpy(p, src, 4u);
        }
        p += 4u;
    }
    return (int)(p - rsp->data);
}

static int event_objects(void *ctx, nd_dl698_object_rsp_t *rsp, uint32_t oad,
                         uint8_t index)
{
    const nd_obj_record_t *record;
    nd_obj_record_addr_t addr;
    uint8_t capture[EVENT_CAPTURE_READ];

    if (index != 0u) {
        return -DAR_OBJECT_UNDEF;
    }
    if (event_record_addr(oad, &record, &addr) < 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    sg_param_read(stategrid_resource_port(ctx), (uint16_t)addr.capture,
                  capture, sizeof(capture));
    uint8_t num = capture[0];
    if (num > (uint8_t)((record->capture_len - 1u) >> 2)) {
        return -DAR_OTHERS_ERROR;
    }
    return event_oad_array(rsp, capture + 1, num, 0u, 0u);
}

static int event_log_peek(void *ctx, uint32_t save, uint8_t *buf,
                          struct circular_info_t *info)
{
    memset(info, 0, sizeof(*info));
    info->end_mark = 0xFFFFFFFFu;
    return nd_log_output_port(stategrid_resource_port(ctx), save, buf, 1u, info);
}

static int event_current_number(void *ctx, nd_dl698_object_rsp_t *rsp,
                                uint32_t oad, uint8_t index, uint8_t kind)
{
    nd_obj_record_addr_t addr;
    uint8_t *p = rsp->data;
    uint8_t suffix = 0u;
    uint16_t need = 3u;

    if (event_record_addr(oad, NULL, &addr) < 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (kind == 0x0Cu) {
        if (index > 4u) {
            return -DAR_OBJECT_UNDEF;
        }
        if (index != 0u && index != 2u) {
            return event_put_null(rsp);
        }
        if (index == 0u) {
            need = 8u;
            suffix = 1u;
        }
    } else if (index != 0u) {
        return -DAR_OBJECT_UNDEF;
    }
    if (!event_fits(rsp, need)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (suffix) {
        *p++ = TYPE_structure;
        *p++ = 4u;
        *p++ = 0u;
    }
    struct circular_info_t info;
    uint8_t temp[1];
    event_log_peek(ctx, addr.save, temp, &info);
    p = event_put_u16(p, info.valid_num);
    if (suffix) {
        *p++ = 0u;
        *p++ = 0u;
    }
    return (int)(p - rsp->data);
}

typedef struct {
    uint16_t off;
    uint8_t tag;
    uint8_t len;
} event_para_field_t;

static const event_para_field_t event_para_fields[] = {
    { (uint16_t)nd_mbase_offset_OverCurrent_threshold(), TYPE_double_long, 4u },
    { (uint16_t)nd_mbase_offset_OverCurrent_duration_para(), TYPE_unsigned, 1u },
    { (uint16_t)nd_mbase_offset_PowerOffS_duration_para(), TYPE_unsigned, 1u },
    { (uint16_t)nd_mbase_offset_EmuErrS_duration_para(), TYPE_unsigned, 1u },
    { (uint16_t)nd_mbase_offset_ZeroLineErrS_Current_threshold(), TYPE_double_long, 4u },
    { (uint16_t)nd_mbase_offset_ZeroLineErrS_rate_threshold(), TYPE_long_unsigned, 2u },
    { (uint16_t)nd_mbase_offset_ZeroLineErrS_duration_para(), TYPE_unsigned, 1u },
};

static int event_para_span(uint16_t oi, uint8_t *first, uint8_t *count)
{
    static const struct {
        uint16_t oi;
        uint8_t first;
        uint8_t count;
    } k_spans[4] = {
        { 0x3005u, 0u, 2u }, { 0x3011u, 2u, 1u },
        { 0x302Fu, 3u, 1u }, { 0x3040u, 4u, 3u },
    };
    for (uint8_t i = 0u; i < 4u; i++) {
        if (k_spans[i].oi == oi) {
            *first = k_spans[i].first;
            *count = k_spans[i].count;
            return 1;
        }
    }
    return -1;
}

int nd_obj_event_para_pack(void *ctx, uint32_t oad,
                           struct event_para_pack_t *pack)
{
    uint8_t *base = (uint8_t *)nd_mb_mbase(ctx);
    uint8_t first, count;

    if (event_para_span(get_OAD_OI(oad), &first, &count) < 0) {
        return -1;
    }
    pack->para_num = count;
    for (uint8_t k = 0u; k < count; k++) {
        const event_para_field_t *f = &event_para_fields[first + k];
        pack->event_para[k].tag = f->tag;
        pack->event_para[k].ctrlblock_para = base + f->off;
        pack->event_para[k].datalen = f->len;
    }
    return 1;
}

static int event_params(void *ctx, nd_dl698_object_rsp_t *rsp, uint32_t oad,
                        uint8_t index)
{
    uint8_t *p = rsp->data;
    uint8_t first_base, count;

    if (event_para_span(get_OAD_OI(oad), &first_base, &count) < 0
        || index > count) {
        return -DAR_OBJECT_UNDEF;
    }
    uint8_t first = (index == 0u) ? 0u : (uint8_t)(index - 1u);
    uint8_t last = (index == 0u) ? count : index;
    uint16_t need = (index == 0u) ? 2u : 0u;
    for (uint8_t i = first; i < last; i++) {
        need = (uint16_t)(need + 1u + event_para_fields[first_base + i].len);
    }
    if (!event_fits(rsp, need)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (index == 0u) {
        *p++ = TYPE_structure;
        *p++ = count;
    }
    uint8_t *base = (uint8_t *)nd_mb_mbase(ctx);
    for (uint8_t i = first; i < last; i++) {
        const event_para_field_t *f = &event_para_fields[first_base + i];
        *p++ = f->tag;
        mem_swap_cpy(p, base + f->off, f->len);
        p += f->len;
    }
    return (int)(p - rsp->data);
}

static int event_current_value(void *ctx, nd_dl698_object_rsp_t *rsp,
                               uint32_t oad, uint8_t index, uint8_t kind)
{
    const nd_obj_record_t *record;
    nd_obj_record_addr_t addr;
    uint8_t *p = rsp->data;
    uint32_t target = oad;
    uint8_t ic24 = (uint8_t)(kind == 0x0Du);

    if (!ic24) {
        if (event_record_addr(oad, &record, &addr) < 0) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (get_OAD_OI(oad) == 0x3023u || index > 1u) {
            return -DAR_OTHERS_ERROR;
        }
        if (!event_fits(rsp, (index == 0u) ? 17u : 15u)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        if (index == 0u) {
            *p++ = 0x01u;
            *p++ = 0x01u;
        }
        *p++ = 0x02u;
        *p++ = 0x02u;
        *p++ = 0u;
    } else {
        if (index > 4u) {
            return -DAR_OTHERS_ERROR;
        }
        if (index != 0u && index != 2u) {
            return event_put_null(rsp);
        }
        if (!event_fits(rsp, (index == 0u) ? 17u : 12u)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        if (index == 0u) {
            *p++ = TYPE_array;
            *p++ = 4u;
            *p++ = 0u;
        } else {
            target += (uint32_t)2u << 13;
        }
        if (event_record_addr(target, &record, &addr) < 0) {
            return -DAR_OBJECT_NOT_EXIST;
        }
    }
    uint32_t sequence = 0u;
    sg_param_read(stategrid_resource_port(ctx), (uint16_t)addr.seq,
                  (uint8_t *)&sequence, sizeof(sequence));
    uint32_t *acc = nd_obj_record_acc_time(ctx, record);
    *p++ = TYPE_structure;
    *p++ = 2u;
    p = event_put_u32(p, sequence);
    p = event_put_u32(p, acc != NULL ? *acc : 0u);
    if (ic24 && index == 0u) {
        *p++ = 0u;
        *p++ = 0u;
    }
    return (int)(p - rsp->data);
}

static void event_put_datetime(uint8_t *p, uint32_t seconds)
{
    struct tm t;
    rtc_localtime(seconds, &t);
    nd_obj_put_tm(p, &t);
}

static int event_append_times(void *ctx, uint8_t *p, uint32_t oad)
{
    void *port = stategrid_resource_port(ctx);
    nd_obj_record_addr_t addr;
    struct circular_info_t info;
    uint8_t temp[EVENT_CAPTURE_READ];

    if (nd_obj_record_resolve(oad, &addr) < 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    event_log_peek(ctx, addr.save, temp, &info);
    if (info.valid_num == 0u) {
        p[0] = 0u;
        p[1] = 0u;
        return 2;
    }
    info.curr_num = (uint16_t)(info.valid_num - 1u);
    nd_log_output_port(port, addr.save, temp, sizeof(temp), &info);
    uint32_t ts[2] = {
        buf_to_uint32_msb(&temp[6]),
        buf_to_uint32_msb(&temp[11]),
    };
    if (ts[1] == 0xFFFFFFFFu && info.valid_num > 1u) {
        info.curr_num = (uint16_t)(info.valid_num - 2u);
        if (nd_log_output_port(port, addr.save, temp, sizeof(temp), &info) >= 0) {
            ts[1] = buf_to_uint32_msb(&temp[11]);
        }
    }
    uint8_t *cur = p;
    for (uint8_t i = 0u; i < 2u; i++) {
        if (i == 1u && ts[1] == 0xFFFFFFFFu) {
            *cur++ = 0u;
        } else {
            event_put_datetime(cur, ts[i]);
            cur += EVENT_TIME_BYTES;
        }
    }
    return (int)(cur - p);
}

static int event_time_status(void *ctx, nd_dl698_object_rsp_t *rsp,
                             uint32_t oad, uint8_t index, uint8_t kind)
{
    uint8_t *p = rsp->data;
    uint8_t ic24 = (uint8_t)(kind == 0x0Eu);

    if (!ic24 && get_OAD_OI(oad) == 0x3023u) {
        return 0;
    }
    if (index > (ic24 ? 4u : 1u) || (ic24 && index == 2u)) {
        return -DAR_OTHERS_ERROR;
    }
    if (ic24 && index != 0u) {
        return event_put_null(rsp);
    }
    if (!event_fits(rsp, (index == 0u) ? 23u : 21u)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (index == 0u) {
        *p++ = TYPE_array;
        *p++ = ic24 ? 4u : 1u;
        if (ic24) {
            *p++ = 0u;
        }
    }
    if (!ic24) {
        *p++ = TYPE_structure;
        *p++ = 2u;
        *p++ = 0u;
    }
    *p++ = TYPE_structure;
    *p++ = 2u;
    int n = event_append_times(ctx, p, oad);
    if (n < 0) {
        return n;
    }
    p += n;
    if (ic24) {
        *p++ = 0u;
        *p++ = 0u;
    }
    return (int)(p - rsp->data);
}

static int event_3320_storage(void *ctx, nd_dl698_object_rsp_t *rsp,
                              const nd_dl698_object_req_t *req)
{
    nd_dl698_report_ctx_t *report =
        ctx != NULL ? nd_sg_profile_report_ctx((stategrid_context_t *)ctx) : NULL;
    uint8_t storage[EVENT_3320_STORAGE_READ];
    uint8_t index = (uint8_t)req->oad;

    if (report == NULL
        || dl698_report_port()->storage(report, ND_DL698_REPORT_STORAGE_READ,
                                        (uint16_t)req->channel, storage,
                                        EVENT_3320_STORAGE_READ) != 0) {
        return -DAR_OTHERS_ERROR;
    }
    uint8_t count = storage[0];
    if (count > (EVENT_3320_STORAGE_READ - 1u) / 4u || index > count) {
        return -DAR_OTHERS_ERROR;
    }
    return event_oad_array(rsp, storage + 1, count, index, 1u);
}

static int event_3320_list(void *ctx, nd_dl698_object_rsp_t *rsp,
                           const nd_dl698_object_req_t *req)
{
    uint8_t *p = rsp->data;

    if ((uint8_t)req->oad != 0u) {
        return -DAR_OTHERS_ERROR;
    }
    if (!event_fits(rsp, 2u)) {
        return -DAR_BUFFER_OVERFLOW;
    }
    *p++ = TYPE_array;
    *p++ = 0u;
    for (uint8_t i = 0u; i < EVENT_OAD_COUNT; i++) {
        uint32_t oad = event_oad_list[i];
        if ((oad & 0xFF000000u) == 0xFF000000u
            || (event_report_flag_mode(ctx, oad, 0u) & 0x03u) == 0u) {
            continue;
        }
        if (!event_fits(rsp, (uint32_t)(p - rsp->data) + 4u)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        *p++ = TYPE_OI;
        p += uint16_to_buf_msb(get_OAD_OI(oad), p);
        rsp->data[1]++;
    }
    return (int)(p - rsp->data);
}

int nd_obj_get_event(void *ctx, const nd_obj_row_t *row,
                     const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp)
{
    static const uint8_t ic24_map[16] = {
        0x00, 0x01, 0x03, 0x0C, 0x05, 0x06, 0x00, 0x02,
        0x00, 0x00, 0x0D, 0x08, 0x09, 0x00, 0x0E, 0x0B,
    };
    static const struct {
        uint16_t id;
        uint8_t oi_lo;
        uint8_t idx;
        uint8_t len;
        uint8_t check;
    } k_fixed[6] = {
        { MeterWr_List,     0x02u, 6u, 52u,  0u },
        { EventClr_List,    0x0Cu, 6u, 7u,   0u },
        { Set_DayTab_Oad,   0x14u, 6u, 5u,   0u },
        { BeforSet_DayTab,  0x14u, 7u, 114u, 1u },
        { Set_Holiday_Oad,  0x15u, 6u, 5u,   0u },
        { BeforSet_Holiday, 0x15u, 7u, 10u,  2u },
    };
    uint16_t oi = get_OAD_OI(req->oad);
    uint8_t index = (uint8_t)req->oad;
    uint8_t attr = row->attr;

    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    if ((oi >> 8) == 0x33u && (uint8_t)(req->oad >> 8) == 0x02u) {
        if ((uint8_t)oi == 0u && index == 0u) {
            return event_put_null(rsp);
        }
        for (uint8_t i = 0u; i < 6u; i++) {
            if ((uint8_t)oi != k_fixed[i].oi_lo || index != k_fixed[i].idx) {
                continue;
            }
            if (!event_fits(rsp, k_fixed[i].len)) {
                return -DAR_BUFFER_OVERFLOW;
            }
            int rc = sg_param_read(stategrid_resource_port(ctx), k_fixed[i].id,
                                   rsp->data, k_fixed[i].len);
            if (k_fixed[i].check != 0u
                && (rc < 0 || rsp->data[0] != k_fixed[i].check
                    || (k_fixed[i].check == TYPE_array && rsp->data[1] > 14u))) {
                rsp->data[0] = 0u;
            }
            return (int)k_fixed[i].len;
        }
    }
    if (oi == 0x3320u) {
        if (attr == 0x02u) {
            return event_3320_storage(ctx, rsp, req);
        }
        if (attr == 0x03u) {
            return event_3320_list(ctx, rsp, req);
        }
        if (attr != 0x01u) {
            return -DAR_OBJECT_NOT_EXIST;
        }
    } else if ((uint16_t)(oi - 0x3000u) <= 8u || oi == 0x300Bu) {
        attr = (attr < 0x10u) ? ic24_map[attr] : 0xFFu;
    }
    if (attr > 0x10u) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if ((((0x1C426u >> attr) & 1u) != 0u)
        && nd_obj_record_find(req->oad) == NULL) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    switch (attr) {
    case 0x01:
        return event_fits(rsp, 4u)
                   ? (int)stategrid_698_logic_name(rsp->data, oi)
                   : -DAR_BUFFER_OVERFLOW;
    case 0x09:
    case 0x10:
        return index != 0u ? -DAR_OBJECT_UNDEF
                           : event_put_tagged_u8(rsp, TYPE_bool, 1u);
    case 0x02:
        return -DAR_RW_REJECT;
    case 0x03:
        return event_objects(ctx, rsp, req->oad, index);
    case 0x04:
    case 0x0C:
        return event_current_number(ctx, rsp, req->oad, index, attr);
    case 0x05: {
        if (index != 0u) {
            return -DAR_OBJECT_UNDEF;
        }
        if (!event_fits(rsp, 3u)) {
            return -DAR_BUFFER_OVERFLOW;
        }
        uint16_t max_num = (oi == 0x3011u || oi == 0x303Cu)
                               ? 100u : (oi == 0x3026u ? 2u : 10u);
        return (int)(event_put_u16(rsp->data, max_num) - rsp->data);
    }
    case 0x06:
    case 0x0F:
        return event_params(ctx, rsp, req->oad, index);
    case 0x07:
    case 0x0D:
        return event_current_value(ctx, rsp, req->oad, index, attr);
    case 0x08:
    case 0x0B: {
        if (index != 0u) {
            return -DAR_OTHERS_ERROR;
        }
        uint8_t val = event_report_flag_mode(ctx, req->oad,
                                             (uint8_t)(attr == 0x0Bu));
        return val == 0xFFu ? -DAR_OBJECT_NOT_EXIST
                            : event_put_tagged_u8(rsp, TYPE_enum, val);
    }
    case 0x0A:
    case 0x0E:
        return event_time_status(ctx, rsp, req->oad, index, attr);
    default:
        return -DAR_OBJECT_NOT_EXIST;
    }
}
