/* State Grid DL/T 698 SET/ACTION handlers, moved from map_698_set and
 * map_698_action behind the profile object model. The wire layouts, storage
 * offsets and legacy error precedence are unchanged; only target header and
 * context access moved behind the profile contracts. */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "components/core/fifo/fifo.h"
#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/protocol/dl698/fr_698_esam.h"
#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/parameter_port.h"
#include "components/services/time_format/time_format.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "components/profiles/stategrid_single/include/display_applications.h"
#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "components/profiles/stategrid_single/include/freeze_applications.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/tariff_applications.h"
#include "components/profiles/stategrid_single/object/nd_obj_meter_type.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/object/nd_obj_record.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "domains/power_control/tariff/tariff.h"

#define ND_SG_EVENT_SET 0xAAu
#define ND_SG_PROGRAM_END 0x03FFFFu

static uint32_t param_addr(uint16_t id)
{
    return get_res(DEV_EEPROM, mbase_block_parameter) + id;
}

static uint32_t static_addr(uint16_t id)
{
    return get_res(DEV_EEPROM, mbase_block_static_eprom) + id;
}

static void set_param_bytes(void *port, uint16_t id, uint8_t *buf,
                            uint16_t len)
{
    (void)nd_set_index_port(port, param_addr(id), buf, len);
}

static void get_param_bytes(void *port, uint16_t id, void *buf, uint16_t len)
{
    (void)nd_get_index_port(port, param_addr(id), (uint8_t *)buf, len);
}

static void set_static_bytes(void *port, uint16_t id, uint8_t *buf,
                             uint16_t len)
{
    (void)nd_set_offset_port(port, static_addr(id), buf, len);
}

static __attribute__((noinline)) void record_event_simple(void *instance,
                                                          uint16_t event_id)
{
    record_event_no_mesg_pro(instance, NULL, event_id, NULL, 1);
}

static void backup_param(void *instance, void *port, uint32_t src_oad,
                         uint16_t dst_id, uint16_t len)
{
    uint8_t temp[114] = { 0 };

    nd_sg698_read_oad(instance, src_oad, temp, len);
    set_param_bytes(port, dst_id, temp, len);
}

static __attribute__((noinline)) void store_oad_record(void *port,
                                                       uint16_t dst_id,
                                                       uint32_t oad)
{
    uint8_t temp[5];

    temp[0] = TYPE_OAD;
    uint32_to_buf_msb(oad, &temp[1]);
    set_param_bytes(port, dst_id, temp, 5);
}

/* Legacy nd_size() accepted any OAD the GET map could answer. Probe the
 * generated GET dispatcher with the scheme bits masked, as the legacy map
 * lookup did. */
int nd_sg698_oad_supported(void *ctx, uint32_t oad)
{
    return nd_sg698_read_oad(ctx, oad & 0xFFFF1FFFu,
                             nd_sg_profile_scratch(ctx), 2048) >= 0;
}

/* ---------------------------------------------------------------- record */

int set_event_report_flag_mode(void *instance, uint32_t oad, uint8_t value,
                               uint8_t mode)
{
    nd_obj_record_addr_t addr;
    uint32_t id;

    if (!nd_mb_valid(instance) || nd_obj_record_find(oad) == NULL
        || nd_obj_record_resolve(oad, &addr) < 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (value > (mode ? 1 : 3)) {
        return -DAR_OTHERS_ERROR;
    }
    id = mode ? addr.report_mode : addr.report_flag;
    if (nd_set_index_port(stategrid_resource_port((stategrid_context_t *)instance),
                          id, &value, 1) <= 0) {
        return -DAR_OTHERS_ERROR;
    }
    return 1;
}

int fr_set_event_report_flag_mode(void *instance, uint32_t oad,
                                  uint8_t *buf, uint8_t mode)
{
    uint8_t *p = buf;
    uint8_t value;
    int ret;

    if ((uint8_t)oad != 0 || p[0] != TYPE_enum) {
        return -DAR_OTHERS_ERROR;
    }
    value = p[1];
    ret = set_event_report_flag_mode(instance, oad, value, mode);
    if (ret <= 0) {
        return ret;
    }
    if (mode == 0) {
        report_3320flag_set_from_698(instance, oad, value);
    }
    stategrid_event_out_check(instance);
    return 2;
}

int event_clear_omd_add(void *instance, uint32_t omd, uint16_t chn)
{
    uint8_t tempbuf[7] = { 0x01, 0x01, 0x53 };

    (void)chn;
    uint32_to_buf_msb(omd, tempbuf + 3);
    return nd_set_index_port(
        stategrid_resource_port((stategrid_context_t *)instance),
        param_addr(EventClr_List), tempbuf, 7);
}

int period_check1(uint16_t oi, uint16_t *capture_period)
{
    uint16_t *ptr = capture_period;
    uint16_t max;

    switch (oi) {
    case 0x5000:
    case 0x5005:
    case 0x5008:
    case 0x5009:
    case 0x500A:
    case 0x500B:
    case 0x5011:
        return ptr[0] == 0 || ptr[0] == 1;
    case 0x5001:
    case 0x5002:
        max = 60;
        break;
    case 0x5003:
        max = 24;
        break;
    case 0x5004:
        max = 28;
        break;
    case 0x5006:
        max = 12;
        break;
    default:
        return false;
    }
    if (ptr[0] > max) {
        return (oi == 0x5006) ? DAR_OTHERS_ERROR : false;
    }
    if (ptr[0] == 0) {
        ptr[0] = 1;
    }
    return true;
}

int period_check2(uint8_t scheme, uint16_t period, uint8_t *period_buf)
{
    uint8_t *tmp = period_buf;

    for (uint8_t i = 0; i < 8; i++) {
        uint16_t value = buf_to_uint16_msb(tmp + 1);
        if (tmp[0] != 0 && (i == scheme ? period != value : period == value)) {
            return false;
        }
        tmp += 3;
    }
    return true;
}

uint8_t capture_check(uint32_t oad, uint8_t *oad_buf)
{
    uint8_t count = oad_buf[0];
    uint8_t *tmp = oad_buf + 1;

    for (uint8_t i = 0; i < count; i++) {
        if (buf_to_uint32_msb(tmp) == oad) {
            return false;
        }
        tmp += 4;
    }
    return true;
}

static int oad_class_ok(uint32_t oad)
{
    uint16_t val = (uint16_t)(0xF000u & (oad >> 16));

    return (val >= 0x8000u && val != 0xF000u) ? -DAR_OTHERS_ERROR : 0;
}

/* ----------------------------------------------------------- event class */

static int event_set_obj(void *ctx, uint32_t oad, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    uint8_t tempbuf[200];
    uint8_t *oadlist = tempbuf;
    uint8_t *p = buf;
    uint8_t i, num, maxnum, schem;
    uint32_t oad_tmp;
    nd_obj_record_addr_t addr;
    const nd_obj_record_t *record;

    if (get_OAD_Index(oad) != 0) {
        return -DAR_RW_REJECT;
    }
    if (get_OAD_OI(oad) == 0x3013
        && nd_mbase_key_state(nd_mb_mbase(ctx)) == false) {
        return -DAR_RW_REJECT;
    }
    record = nd_obj_record_find(oad);
    if (record == NULL || nd_obj_record_resolve(oad, &addr) < 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    maxnum = (uint8_t)((record->capture_len - 1) / 4);
    p++;
    num = *p++;
    if (num > maxnum) {
        return -DAR_OTHERS_ERROR;
    }
    *oadlist++ = num;
    for (i = 0; i < num; i++) {
        p++;
        oad_tmp = buf_to_uint32_msb(p);
        schem = get_OAD_Schem(oad_tmp);
        if (schem < 1 || schem > 4) {
            return -DAR_OTHERS_ERROR;
        }
        if (nd_obj_oi_meter_type_valid(ctx, get_OAD_OI(oad_tmp)) < 0
            || !nd_sg698_oad_supported(ctx, oad_tmp)) {
            return -DAR_RW_REJECT;
        }
        memcpy(oadlist, p, 4);
        oadlist += 4;
        p += 4;
    }
    if (event_record_size_sectors(ctx, tempbuf, oad) <= 0) {
        return -DAR_BUFFER_OVERFLOW;
    }
    (void)nd_set_index_port(port, addr.capture, tempbuf,
                            (uint16_t)(1 + num * 4));
    (void)modify_capture_clr_pro(ctx, oad);
    (void)stategrid_report_3320_list_confirmed_all_channel(ctx, oad);
    return (int)(p - buf);
}

static int event_set_para(void *ctx, uint32_t oad, uint8_t *buf)
{
    struct event_para_pack_t para_pack;
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    uint8_t *p = buf;
    uint8_t i, count, index = (uint8_t)oad;
    uint16_t s_len;

    memset(&para_pack, 0, sizeof(para_pack));
    if (nd_obj_event_para_pack(ctx, oad, &para_pack) < 0
        || (oad & 0xFFFF0000u) == 0x30110000u) {
        return -DAR_OTHERS_ERROR;
    }
    count = para_pack.para_num;
    if (index > count) {
        return -DAR_OTHERS_ERROR;
    }
    uint8_t start = index ? (uint8_t)(index - 1) : 0;
    uint8_t n = index ? 1 : count;
    if (index == 0) {
        if (p[0] != TYPE_structure || p[1] != count) {
            return -DAR_OTHERS_ERROR;
        }
        p += 2;
    }
    for (i = start; i < start + n; i++) {
        if (*p != para_pack.event_para[i].tag) {
            return -DAR_OTHERS_ERROR;
        }
        p++;
        mem_swap_cpy(para_pack.event_para[i].ctrlblock_para, p,
                     para_pack.event_para[i].datalen);
        p += para_pack.event_para[i].datalen;
    }
    s_len = (uint16_t)(nd_mb_offset_zero_line_errs_duration_para()
                       - nd_mb_offset_over_current_threshold()
                       + sizeof(nd_mbase_ZeroLineErrS_duration_para(m)));
    set_static_bytes(port, nd_mb_offset_over_current_threshold(),
                     (uint8_t *)&nd_mbase_OverCurrent_threshold(m), s_len);
    return (int)(p - buf);
}

int nd_obj_set_event(void *ctx, const nd_obj_row_t *row,
                     const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp)
{
    uint16_t oi;
    uint8_t attr;
    uint8_t *buf = (uint8_t *)req->data;

    (void)row;
    (void)rsp;
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    oi = get_OAD_OI(req->oad);
    attr = get_OAD_Attribute(req->oad);
    int base = ((oi >= 0x3000u && oi <= 0x3008u) || oi == 0x300Bu);
    uint8_t a0 = base ? 2 : 3;
    if (attr == a0) {
        return event_set_obj(ctx, req->oad, buf);
    }
    if (attr == (uint8_t)(a0 + 3)) {
        return event_set_para(ctx, req->oad, buf);
    }
    if (attr == (base ? 11 : 8)) {
        return fr_set_event_report_flag_mode(ctx, req->oad, buf, 0);
    }
    if (attr == (base ? 15 : 11)) {
        return fr_set_event_report_flag_mode(ctx, req->oad, buf, 1);
    }
    return -DAR_RW_REJECT;
}

static int event_edit_capture(void *ctx, uint32_t id, uint8_t *buf, int add)
{
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    uint8_t tempbuf[200];
    uint8_t *p = buf;
    uint8_t i, num, maxnum, found = 0;
    uint16_t oi;
    uint32_t capture_oad;
    nd_obj_record_addr_t addr;
    const nd_obj_record_t *record;

    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    record = nd_obj_record_find(id);
    if (record == NULL || nd_obj_record_resolve(id, &addr) < 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    maxnum = (uint8_t)((record->capture_len - 1) / 4);
    oi = get_OAD_OI(id);
    if (*p != TYPE_OAD || (id & 0xF0000000u) != 0x30000000u) {
        return -DAR_TYPE_NOT_MATCH;
    }
    capture_oad = buf_to_uint32_msb(p + 1);
    if (oi == 0x3013
        && nd_mbase_key_state(nd_mb_mbase(ctx)) == false) {
        return -DAR_RW_REJECT;
    }
    if (add) {
        uint8_t schem = get_OAD_Schem(capture_oad);

        if (nd_obj_oi_meter_type_valid(ctx, get_OAD_OI(capture_oad)) < 0
            || !nd_sg698_oad_supported(ctx, capture_oad)) {
            return -DAR_RW_REJECT;
        }
        if (schem < 1 || schem > 4) {
            return -DAR_OTHERS_ERROR;
        }
    } else {
        int ret = oad_class_ok(capture_oad);

        if (ret < 0) {
            return ret;
        }
    }
    if (nd_get_index_port(port, addr.capture, tempbuf,
                          sizeof(tempbuf)) < 0) {
        if (!add) {
            return -DAR_OTHERS_ERROR;
        }
        tempbuf[0] = 0;
    }
    num = tempbuf[0];
    if (add) {
        if (num >= maxnum) {
            return -DAR_BUFFER_OVERFLOW;
        }
    } else if (num > maxnum || num == 0) {
        return -DAR_OTHERS_ERROR;
    }
    for (i = 0; i < num; i++) {
        if (capture_oad == buf_to_uint32_msb(tempbuf + 1 + i * 4)) {
            found = 1;
            break;
        }
    }
    if (add) {
        if (found) {
            return -DAR_RW_REJECT;
        }
        memcpy(tempbuf + 1 + num * 4, p + 1, 4);
        tempbuf[0] = (uint8_t)(num + 1);
        if (event_record_size_sectors(ctx, tempbuf, id) <= 0) {
            return -DAR_BUFFER_OVERFLOW;
        }
    } else {
        if (!found) {
            return -DAR_OTHERS_ERROR;
        }
        size_t move_len = (size_t)record->capture_len
                          - (size_t)(1 + i * 4);
        if (move_len > 4u) {
            memmove(tempbuf + 1 + i * 4, tempbuf + 5 + i * 4,
                    move_len - 4u);
        }
        memset(tempbuf + record->capture_len - 4, 0, 4);
        tempbuf[0] = (uint8_t)(num - 1);
    }
    if (nd_set_index_port(port, addr.capture, tempbuf,
                          record->capture_len) < 0) {
        return -DAR_OTHERS_ERROR;
    }
    if (modify_capture_clr_pro(ctx, id) < 0) {
        return -DAR_OTHERS_ERROR;
    }
    (void)stategrid_report_3320_list_confirmed_all_channel(ctx, id);
    return 5;
}

int nd_obj_action_event(void *ctx, const nd_obj_row_t *row,
                        const nd_dl698_object_req_t *req,
                        nd_dl698_object_rsp_t *rsp)
{
    uint8_t *p = (uint8_t *)req->data;
    uint8_t method;
    uint16_t oi;
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);

    (void)row;
    (void)rsp;
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    oi = get_OAD_OI(req->oad);
    method = (uint8_t)((req->oad >> 8) & 0xFFu);
    switch (method) {
    case 1:
        if (p[0] != TYPE_integer || p[1] != 0) {
            return -DAR_OTHERS_ERROR;
        }
        p += 2;
        if (nd_mbase_factor_mode(m) == false
            && (req->time_tag_valid != 1 || req->time_tag[0] == 0)) {
            return -DAR_TIME_TAG_INVALID;
        }
        if (oi >= 0x3013u && oi <= 0x3015u) {
            return -DAR_RW_REJECT;
        }
        (void)event_clear_omd_add(ctx, req->oad, 0);
        if (clr_record(ctx, req->oad) < 0) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        (void)stategrid_report_3320_list_confirmed_all_channel(ctx, req->oad);
        nd_mbase_flag_event_clear(m) = 0;
        record_event_simple(ctx, EventClrS);
        return (int)(p - (uint8_t *)req->data);
    case 4:
    case 5:
        return event_edit_capture(ctx, req->oad, p, method == 4);
    default:
        return -DAR_RW_REJECT;
    }
}

/* --------------------------------------------------------- parameter SET */

typedef struct {
    uint16_t s_index;
    uint16_t oad;
    uint8_t atr;
    uint8_t offset;
    uint8_t len;
    uint8_t flags;
} general_set4_t;

#define SET4_REJECT 0x01u
#define SET4_FACTORY 0x02u
#define SET4_FACTORY_ASCII 0x04u
#define SET4_ASSET 0x08u
#define SET4_WEEKEND 0x10u
#define SET4_WEEKDAY 0x20u
#define SET4_CHANGE_TIME 0x40u
#define SET4_PASSWORD 0x80u

static const general_set4_t set4300_table[] = {
    { Device_descriptor, 0x0200, 0x02, 0x02, 32, 0 },
    { Factory_No, 0x0301, 0x03, 0x02, 4, 0 },
    { Version_SoftWare, 0x0302, 0x03, 0x02, 4, 0 },
    { Date_SoftWare, 0x0303, 0x03, 0x02, 6, 0 },
    { Version_HardWare, 0x0304, 0x03, 0x02, 4, 0 },
    { Date_HardWare, 0x0305, 0x03, 0x02, 6, 0 },
    { Extend_Info, 0x0306, 0x03, 0x02, 8, 0 },
    { Produced_Date, 0x0400, 0x04, 0x01, 7, 0 },
    { FollowReport_en, 0x0700, 0x07, 0x01, 1, 0 },
    { ActiveReport_en, 0x0800, 0x08, 0x01, 1, 0 },
    { Comm_Master_en, 0x0900, 0x09, 0x01, 1, 0 },
};

static const general_set4_t general_set4_table[] = {
    { SeasonTable_Changetime, 0x4008, 0x02, 0x01, 7, SET4_CHANGE_TIME },
    { DayTable_Changetime, 0x4009, 0x02, 0x01, 7, SET4_CHANGE_TIME },
    { Weekend, 0x4012, 0x02, 0x02, 1, SET4_WEEKEND },
    { WeekendFee, 0x4013, 0x02, 0x01, 1, SET4_WEEKDAY },
    { Meter_CT, 0x401C, 0x02, 0x01, 4, SET4_REJECT },
    { Meter_PT, 0x401D, 0x02, 0x01, 4, SET4_REJECT },
    { Pulse_Width, 0x4102, 0x02, 0x01, 1, SET4_FACTORY },
    { ASCII_AssetsMan, 0x4103, 0x02, 0x02, 32, SET4_ASSET },
    { ASCII_Un, 0x4104, 0x02, 0x02, 6, SET4_FACTORY },
    { ASCII_Ib, 0x4105, 0x02, 0x02, 6, SET4_FACTORY },
    { ASCII_Imax, 0x4106, 0x02, 0x02, 6, SET4_FACTORY },
    { ASCII_Imin, 0x4106, 0x03, 0x02, 6, 0 },
    { ASCII_Itr, 0x4106, 0x04, 0x02, 6, 0 },
    { ASCII_AccuracyClass1, 0x4107, 0x02, 0x02, 4, SET4_FACTORY },
    { Meter_Const1, 0x4109, 0x02, 0x01, 4, SET4_FACTORY },
    { ASCII_MeterType, 0x410B, 0x02, 0x02, 32, SET4_FACTORY_ASCII },
    { SoftWareNo, 0x4111, 0x02, 0x02, 16, SET4_FACTORY_ASCII },
    { Meter_Password, 0x4401, 0x02, 0x02, 8, SET4_PASSWORD },
};

static int store_set4_row(void *instance, uint8_t *p, uint16_t buf_size,
                          const general_set4_t *entry, int event_out)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *ptr_tmp = nd_sg_profile_scratch(instance);
    uint16_t tag_datalen = axdr_get_len(p, buf_size);
    uint16_t datalen;

    memset(ptr_tmp, 0, entry->offset + entry->len);
    if (entry->offset > tag_datalen) {
        return -DAR_OTHERS_ERROR;
    }
    datalen = (uint16_t)(tag_datalen - entry->offset);
    if (datalen > entry->len) {
        return -DAR_BUFFER_OVERFLOW;
    }
    ndv_memcopy(ptr_tmp, p + entry->offset, datalen);
    set_param_bytes(port, entry->s_index, ptr_tmp, entry->len);
    if (event_out) {
        stategrid_event_out_check(instance);
    }
    return tag_datalen;
}

static int general_set_4_para(void *instance, uint32_t id, uint8_t *buf,
                              uint16_t buf_size)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint16_t oad = (uint16_t)(id >> 16);
    uint8_t attribute = (uint8_t)((id & 0x00001F00u) >> 8);
    uint8_t *p = buf;
    uint8_t timer[6];

    for (const general_set4_t *entry = general_set4_table;
         entry < general_set4_table
                     + sizeof(general_set4_table) / sizeof(general_set4_table[0]);
         entry++) {
        if (oad != entry->oad) {
            continue;
        }
        uint8_t flags = entry->flags;
        if (attribute != 0x02) {
            return -DAR_RW_REJECT;
        }
        if (flags & SET4_REJECT) {
            return -DAR_RW_REJECT;
        }
        if ((flags & (SET4_FACTORY | SET4_FACTORY_ASCII))
            && nd_mbase_factor_mode(m) == false) {
            return -DAR_RW_REJECT;
        }
        if ((flags & (SET4_FACTORY_ASCII | SET4_ASSET)) && *p != 0x0A) {
            return (flags & SET4_ASSET) ? -DAR_TYPE_NOT_MATCH
                                        : -DAR_RW_REJECT;
        }
        if (flags & (SET4_WEEKEND | SET4_WEEKDAY)) {
            if (flags & SET4_WEEKEND) {
                if (*p != 4) {
                    return -DAR_TYPE_NOT_MATCH;
                }
            } else {
                if (*p != 17) {
                    return -DAR_TYPE_NOT_MATCH;
                }
                if (p[1] == 0 || p[1] > ND_TARIFF_MAX_DAY_TABLES) {
                    return -DAR_OTHERS_ERROR;
                }
                nd_sg698_read_oad(instance, id, timer, 2);
                set_param_bytes(port, BeforSet_WeekTab, timer, 2);
                record_event_simple(instance, WeekTabWrS);
            }
            nd_mbase_Fee(m) |= F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
        } else if (flags & SET4_CHANGE_TIME) {
            if (!(p[7] == 0xFF
                  && (p[1] | p[2] | p[3] | p[4] | p[5] | p[6]) == 0)) {
                uint16_t year2;

                year2 = buf_to_uint16_msb(p + 1);
                if (year2 < 2000 && year2 > 0) {
                    return -DAR_RW_REJECT;
                }
                year2 = (uint16_t)(year2 - 2000);
                timer[0] = p[4];
                timer[1] = p[3];
                timer[2] = (uint8_t)year2;
                timer[3] = p[5];
                timer[4] = p[6];
                timer[5] = 0;
                if (Time_Format_Check(&timer[3]) || Date_Format_Check(timer)) {
                    return -DAR_OTHERS_ERROR;
                }
            }
            p[7] = 0xFF;
            nd_mbase_Fee(m) |= F_ChangeTmOn;
        } else if (flags & SET4_PASSWORD) {
            nd_mbase_password_err_cnt(m) = 0;
        }
        return store_set4_row(instance, p, buf_size, entry, 0);
    }
    return 0;
}

static int proto_len_ok(const uint8_t *p, uint8_t maxlen)
{
    return p[0] == TYPE_visible_string && p[1] <= maxlen - 1;
}

static int set_support_protocol_list(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t *tmp = nd_sg_profile_scratch(instance);
    uint8_t *tmp_cache = tmp;
    uint8_t index = (uint8_t)(id & 0xFFu);
    uint8_t i, count, len, maxlen;

    if (!nd_mb_valid(instance)) {
        return -DAR_OTHERS_ERROR;
    }
    if (index > 3) {
        return -DAR_OTHERS_ERROR;
    }
    maxlen = (uint8_t)((76 - 1) / 3);
    if (index == 0) {
        count = p[1];
        if (p[0] != TYPE_array || count > 3) {
            return -DAR_OTHERS_ERROR;
        }
        p += 2;
        *tmp++ = count;
        for (i = 0; i < count; i++) {
            len = p[1];
            if (!proto_len_ok(p, maxlen)) {
                return -DAR_OTHERS_ERROR;
            }
            ndv_memcopy(tmp, &p[1], (uint16_t)(len + 1));
            p += len + 2;
            tmp += maxlen;
        }
        uint16_t out_len = (uint16_t)(tmp - tmp_cache);
        set_param_bytes(port, Protocol_List, tmp_cache, out_len);
        p += out_len;
    } else {
        len = p[1];
        if (!proto_len_ok(p, maxlen)) {
            return -DAR_OTHERS_ERROR;
        }
        get_param_bytes(port, Protocol_List, tmp_cache, 76);
        ndv_memcopy(tmp_cache + (index - 1) * maxlen + 1, &p[1], len + 1);
        set_param_bytes(port, Protocol_List, tmp_cache, 76);
        p += len + 2;
    }
    return (int)(p - buf);
}

static __attribute__((noinline)) int parse_datetime(const uint8_t *p, uint8_t *timer,
                          uint16_t max_year)
{
    uint16_t year2 = buf_to_uint16_msb((uint8_t *)p);

    if (year2 < 2000 || (max_year != 0 && year2 >= max_year)) {
        return 0;
    }
    year2 = (uint16_t)(year2 - 2000);
    timer[0] = p[3];
    timer[1] = p[2];
    timer[2] = (uint8_t)year2;
    timer[3] = p[4];
    timer[4] = p[5];
    timer[5] = p[6];
    return !(Date_Format_Check(timer) || Time_Format_Check(&timer[3]));
}

static int set4300(void *instance, uint32_t id, uint8_t *buf, uint16_t buf_size)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t *p = buf;
    uint8_t j, i, timer[6], num, tmpbuf[13] = { 0 };
    uint16_t idl = (uint16_t)(id & 0xFFFFu);
    uint32_t chn;

    if (!nd_mb_valid(instance)) {
        return -DAR_OTHERS_ERROR;
    }
    for (i = 0; i < sizeof(set4300_table) / sizeof(set4300_table[0]); i++) {
        if (idl != set4300_table[i].oad) {
            continue;
        }
        switch (idl) {
        case 0x0200:
        case 0x0400:
            if (nd_mbase_factor_mode(m) == false) {
                return -DAR_RW_REJECT;
            }
            if (idl == 0x0200) {
                if (p[1] > 32) {
                    return -DAR_TYPE_NOT_MATCH;
                }
                break;
            }
            if (!parse_datetime(p + 1, timer, 0)) {
                return -DAR_RW_REJECT;
            }
            break;
        case 0x0700:
        case 0x0800:
            if (*p != 3) {
                return -DAR_TYPE_NOT_MATCH;
            }
            break;
        default:
            break;
        }
        return store_set4_row(instance, p, buf_size, &set4300_table[i], 1);
    }

    switch (idl) {
    case 0x0300:
        if (nd_mbase_factor_mode(m) == false) {
            return -DAR_RW_REJECT;
        }
        num = p[1];
        if (p[0] != TYPE_structure || num != 6) {
            return -DAR_TYPE_NOT_MATCH;
        }
        p += 2;
        for (j = 1; j <= 6; j++) {
            const general_set4_t *entry = &set4300_table[j];

            if (p[0] != TYPE_visible_string || p[1] != entry->len) {
                return -DAR_TYPE_NOT_MATCH;
            }
            p += entry->offset;
            set_param_bytes(port, entry->s_index, p, entry->len);
            p += entry->len;
        }
        return (int)(p - buf);
    case 0x0600:
    case 0x0601:
    case 0x0602:
    case 0x0603:
        if (nd_mbase_factor_mode(m) == false) {
            return -DAR_RW_REJECT;
        }
        return set_support_protocol_list(instance, id, buf);
    case 0x0A00:
        num = p[1];
        if (p[0] != TYPE_array || num > 3) {
            return -DAR_TYPE_NOT_MATCH;
        }
        p += 2;
        tmpbuf[0] = num;
        for (i = 0; i < num; i++) {
            if (*p++ != TYPE_OAD) {
                return -DAR_OTHERS_ERROR;
            }
            chn = buf_to_uint32_msb(p);
            p += 4;
            if (chn != 0xf2010201u && chn != 0xf2090201u) {
                return -DAR_OTHERS_ERROR;
            }
            uint32_to_buf_lsb(chn, &tmpbuf[4 * i + 1]);
        }
        set_param_bytes(port, Report_channel, tmpbuf, 13);
        stategrid_event_out_check(instance);
        return (int)(p - buf);
    default:
        return -DAR_RW_REJECT;
    }
}

static uint8_t lcd_data_chk(uint8_t *p)
{
    if (p[3] < 5 || p[3] > 30) {
        return 1;
    }
    if (p[14] > 4 || p[16] > 4) {
        return 1;
    }
    if (p[18] > 1) {
        return 1;
    }
    return 0;
}

static int check_data_400c(uint8_t *p, uint8_t index)
{
    static const uint8_t max_v[5] = {
        ND_TARIFF_MAX_SEASONS, ND_TARIFF_MAX_DAY_TABLES,
        ND_TARIFF_MAX_PERIODS, ND_TARIFF_MAX_FEES, ND_TARIFF_MAX_HOLIDAYS,
    };
    static const uint8_t err_dar[5] = {
        DAR_TIME_ZONE_EXCEED, DAR_OTHERS_ERROR, DAR_DAY_INTERVAL_EXCEED,
        DAR_TARIFF_NUM_EXCEED, DAR_BUFFER_OVERFLOW,
    };

    if (index >= 5 || p[1] <= max_v[index]) {
        return 0;
    }
    return err_dar[index];
}

int after_Time_set_hook(void *instance)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);

    record_rollback_after_set_time(instance, 0);
    nd_mbase_Fee(m) |= F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
    nd_mbase_RTCErrS_status(m) = 0;
    clr_last_bill_time(instance, LastBillingTime);
    clr_last_bill_time(instance, LastDayFreezTime);
    {
        struct tm *time = nd_sg_profile_time_mut((stategrid_context_t *)instance);
        if (time->tm_sec == 0) {
            time->tm_sec = 1;
        }
    }
    write_powerdown_time(instance);
    return 1;
}

unsigned long GetTotalSec(unsigned char *Addr)
{
    unsigned long Min = GetTotalMin(Addr + 1);
    unsigned long Sec = *Addr;
    return Sec + Min * 60;
}

static int rtc_finish_set(void *instance, uint8_t *p,
                          const uint8_t *week_src, uint16_t event_id,
                          int check_day)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t raw[7];
    uint8_t saved[7];
    uint8_t settime[7];
    uint16_t oad;

    rtc_get_from_tm(instance, raw);
    mem_swap_cpy(saved, raw, 7);
    set_param_bytes(port, BeforSetT_Time, saved, 7);
    oad = buf_to_uint16_msb(p);
    settime[5] = BYTE_BCD((uint8_t)(oad - 2000));
    p += 2;
    settime[4] = BYTE_BCD(*p++);
    settime[3] = BYTE_BCD(*p++);
    settime[2] = BYTE_BCD(*p++);
    settime[1] = BYTE_BCD(*p++);
    settime[0] = BYTE_BCD(*p++);
    settime[6] = GetWeek((unsigned char *)week_src);
    (void)write_mcu_rtc(0, settime, 7);
    (void)read_mcu_rtc(0x00, nd_sg_profile_time_mut(
                                (stategrid_context_t *)instance));
    if (check_day) {
        uint16_t old_year;
        const struct tm *now =
            nd_sg_profile_time((stategrid_context_t *)instance);

        old_year = buf_to_uint16_msb(saved);
        if (saved[3] != (uint8_t)now->tm_mday
            || saved[2] != (uint8_t)(now->tm_mon + 1)
            || old_year != (uint16_t)(now->tm_year + 1900)) {
            nd_mbase_boardadjtime(nd_mb_mbase(instance)) = 0;
        }
    }
    rtc_get_from_tm(instance, raw);
    mem_swap_cpy(saved, raw, 7);
    set_param_bytes(port, AfterSetT_Time, saved, 7);
    record_event_simple(instance, event_id);
    (void)after_Time_set_hook(instance);
    return 8;
}

static int set_4000_time(void *instance, uint32_t id, uint8_t *buf)
{
    uint8_t *p = buf;
    uint8_t timer[6];

    (void)id;
    if (p[0] != TYPE_date_time_s) {
        return -DAR_TYPE_NOT_MATCH;
    }
    p++;
    if (!parse_datetime(p, timer, 2100)) {
        return -DAR_OTHERS_ERROR;
    }
    return rtc_finish_set(instance, p, timer, SetTimeS, 1);
}

static int set_4000_limit(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t *p = buf;
    uint8_t index = (uint8_t)(id & 0xFFu);

    if (index > 2) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (index == 0) {
        p += 2;
    }
    if (index == 0 || index == 1) {
        p++;
        nd_mbase_Limit_T_Min(m) = buf_to_uint16_msb(p);
        set_static_bytes(port, nd_mb_offset_limit_t_min(),
                         (uint8_t *)&nd_mbase_Limit_T_Min(m), 2);
        p += 2;
    }
    if (index == 0 || index == 2) {
        p++;
        nd_mbase_Limit_T_Max(m) = buf_to_uint16_msb(p);
        set_static_bytes(port, nd_mb_offset_limit_t_max(),
                         (uint8_t *)&nd_mbase_Limit_T_Max(m), 2);
        p += 2;
    }
    return (int)(p - buf);
}

static int set_4001_address(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t *p = buf;
    uint16_t oad = (uint16_t)(id >> 16);
    uint8_t buffer[6] = { 0 };
    uint8_t len;

    if (get_OAD_Attribute(id) != 0x02) {
        return -DAR_RW_REJECT;
    }
    len = p[1];
    if (len <= 6) {
        memcpy(&buffer[6 - len], p + 2, (size_t)len);
    } else {
        return -DAR_BUFFER_OVERFLOW;
    }
    p += 2;
    if (BCD_Check(buffer, 6) == 1) {
        return -DAR_TYPE_NOT_MATCH;
    }
    if (oad == 0x4001) {
        mem_swap_cpy(nd_mbase_tsa(m), buffer, 6);
        set_static_bytes(port, nd_mb_offset_tsa(), nd_mbase_tsa(m), 6);
    } else {
        set_param_bytes(port, User_Number, buffer, 6);
    }
    p += len;
    return (int)(p - buf);
}

static int set_4004_location(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t index = (uint8_t)(id & 0xFFu);
    uint8_t len;

    if (get_OAD_Attribute(id) != 0x02) {
        return -DAR_RW_REJECT;
    }
    if (index == 0) {
        if (p[5] > 1 || p[15] > 1) {
            return -DAR_BUFFER_OVERFLOW;
        }
        p += 2;
        set_param_bytes(port, Meter_Location1, p, 10);
        p += 10;
        set_param_bytes(port, Meter_Location2, p, 10);
        p += 10;
        set_param_bytes(port, Meter_Location3, p, 5);
        p += 5;
        return (int)(p - buf);
    }
    if (index == 1) {
        set_param_bytes(port, Meter_Location1, p, 10);
        len = 10;
    } else if (index == 2) {
        set_param_bytes(port, Meter_Location2, p, 10);
        len = 10;
    } else if (index == 3) {
        set_param_bytes(port, Meter_Location3, p, 5);
        len = 5;
    } else {
        return -DAR_RW_REJECT;
    }
    p += len;
    return (int)(p - buf);
}

static int set_4007_lcd(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t index = (uint8_t)(id & 0xFFu);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    typedef struct {
        uint16_t off;
        uint8_t len;
        uint8_t min;
        uint8_t max;
    } lcd_field_t;
    static const lcd_field_t fields[7] = {
        { (uint16_t)nd_mbase_offset_lcd_poweron_all_dis_time(), 1, 5, 30 },
        { (uint16_t)nd_mbase_offset_backlight_key_time(), 2, 0, 255 },
        { (uint16_t)nd_mbase_offset_lcd_checkdis_keep_sec(), 2, 0, 255 },
        { (uint16_t)nd_mbase_offset_lcd_nopower_key_keep_sec(), 2, 0, 255 },
        { (uint16_t)nd_mbase_offset_energy_point(), 1, 0, 4 },
        { (uint16_t)nd_mbase_offset_power_point(), 1, 0, 4 },
        { (uint16_t)nd_mbase_offset_lcd_12_mean(), 1, 0, 1 },
    };
    uint8_t i;

    if (get_OAD_Attribute(id) != 0x02) {
        return -DAR_OTHERS_ERROR;
    }
    if (index == 0) {
        if (lcd_data_chk(p)) {
            return -DAR_OTHERS_ERROR;
        }
        p += 2;
        for (i = 0; i < 7; i++) {
            p++;
            mem_swap_cpy((uint8_t *)m + fields[i].off, p, fields[i].len);
            p += fields[i].len;
        }
        uint16_t s_len = (uint16_t)(nd_mb_offset_lcd_autodis_list_num()
                                    - fields[0].off);
        set_static_bytes(port, fields[0].off, (uint8_t *)m, s_len);
        return (int)(p - buf);
    }
    if (index >= 8) {
        return -DAR_OTHERS_ERROR;
    }
    {
        const lcd_field_t *f = &fields[index - 1];

        if (p[1] < f->min || p[1] > f->max) {
            return -DAR_OTHERS_ERROR;
        }
        p++;
        mem_swap_cpy((uint8_t *)m + f->off, p, f->len);
        set_static_bytes(port, f->off, (uint8_t *)m + f->off, f->len);
        p += f->len;
        return (int)(p - buf);
    }
}

static int set_4011_holiday(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t *p = buf;
    uint8_t index = (uint8_t)(id & 0xFFu);
    uint8_t buffer[6];
    uint8_t timer[6];
    uint16_t year2;
    if (index == 0 || index > ND_TARIFF_MAX_HOLIDAYS) {
        return -DAR_RW_REJECT;
    }
    if (p[3] != 0xFF || p[4] != 0xFF || p[5] != 0xFF || p[6] != 0xFF
        || p[7] != 0xFF || p[9] != 0xFF) {
        if (p[9] == 0 || p[9] > ND_TARIFF_MAX_DAY_TABLES) {
            return -DAR_RW_REJECT;
        }
        year2 = buf_to_uint16_msb(p + 3);
        if (year2 < 2000) {
            return -DAR_OTHERS_ERROR;
        }
        year2 = (uint16_t)(year2 - 2000);
        timer[0] = p[6];
        timer[1] = p[5];
        timer[2] = (uint8_t)year2;
        if (Date_Format_Check(timer)) {
            return -DAR_OTHERS_ERROR;
        }
        if (p[7] != GetWeek(timer)) {
            return -DAR_RW_REJECT;
        }
    }
    backup_param(instance, port, id, BeforSet_Holiday, 10);
    store_oad_record(port, Set_Holiday_Oad, id);
    p += 3;
    memcpy(buffer, p, 5);
    p += 6;
    buffer[5] = *p++;
    set_param_bytes(port, (uint16_t)(HoliDay_Table + (index - 1)), buffer, 6);
    record_event_simple(instance, HolidayWrS);
    nd_mbase_Fee(m) |= F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
    return (int)(p - buf);
}

static int tariff_flow_ok(const uint8_t *buffer, uint8_t num, int day)
{
    uint16_t max_v = 0;
    uint16_t last_v = 0xFFFF;
    uint16_t first_v = 0;
    uint8_t first_fee = 1;
    uint8_t last_fee = 1;
    uint16_t rotate = day ? 1440u : 0x1200u;
    uint16_t spacing = day ? 15u : 1u;

    for (uint8_t i = 0; i < num; i++) {
        uint8_t hi = buffer[i * 3];
        uint8_t lo = buffer[i * 3 + 1];
        uint8_t fee = buffer[i * 3 + 2];
        uint16_t cur = day
            ? (uint16_t)((uint16_t)hi * 60u + lo + max_v)
            : (uint16_t)(((uint16_t)hi << 8) | lo) + max_v;

        if (last_v == 0xFFFF) {
            first_v = cur;
            first_fee = fee;
        } else {
            if (cur < last_v) {
                if (max_v == 0) {
                    max_v = rotate;
                    cur = (uint16_t)(cur + max_v);
                } else {
                    return -DAR_RW_REJECT;
                }
            }
            if (max_v && (uint16_t)(cur - max_v + spacing) > first_v
                && ((uint16_t)(cur - max_v) != first_v || fee != first_fee)) {
                return -DAR_RW_REJECT;
            }
            if (fee != last_fee && cur < (uint16_t)(last_v + spacing)) {
                return -DAR_RW_REJECT;
            }
        }
        last_v = cur;
        last_fee = fee;
    }
    return 0;
}

static void tariff_fill_tail(uint8_t *buffer, uint8_t num, uint8_t total)
{
    for (uint8_t i = num; i < total; i++) {
        buffer[i * 3] = buffer[(num - 1) * 3];
        buffer[i * 3 + 1] = buffer[(num - 1) * 3 + 1];
        buffer[i * 3 + 2] = buffer[(num - 1) * 3 + 2];
    }
}

static void tariff_parse_entries(const uint8_t *p, uint8_t num,
                                 uint8_t *buffer,
                                 nd_tariff_interval_t *entries)
{
    for (uint8_t i = 0; i < num; i++) {
        uint8_t hi = p[3];
        uint8_t lo = p[5];
        uint8_t fee = p[7];

        buffer[i * 3] = hi;
        buffer[i * 3 + 1] = lo;
        buffer[i * 3 + 2] = fee;
        entries[i].start = (uint16_t)(((uint16_t)hi << 8) | lo);
        entries[i].value = fee;
        p += 8;
    }
}

static int set_tariff_table(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t *p = buf;
    uint16_t oad = (uint16_t)(id >> 16);
    uint8_t index = (uint8_t)(id & 0xFFu);
    uint8_t buffer[42];
    uint8_t temp[3] = { 0 };
    uint8_t i, num, count = 0;
    uint16_t addr;
    nd_tariff_interval_t entries[ND_TARIFF_MAX_PERIODS];
    nd_tariff_error_t error;

    if (oad == 0x4014u || oad == 0x4015u) {
        if (index > ND_TARIFF_MAX_SEASONS) {
            return -DAR_TIME_ZONE_EXCEED;
        }
        if (oad == 0x4014u && nd_mbase_factor_mode(m) == false) {
            return -DAR_RW_REJECT;
        }
        addr = (oad == 0x4014u) ? Season_Table0 : Season_Table1;
        if (index == 0) {
            num = p[1];
            if (num > ND_TARIFF_MAX_SEASONS) {
                return -DAR_TIME_ZONE_EXCEED;
            }
            if (num == 0) {
                return -DAR_RW_REJECT;
            }
            p += 2;
            tariff_parse_entries(p, num, buffer, entries);
            p += (uint16_t)(num * 8);
            if (tariff_flow_ok(buffer, num, 0) < 0) {
                return -DAR_RW_REJECT;
            }
            get_param_bytes(port, (uint16_t)(SeasonDay_Para + 1), &count, 1);
            error = nd_tariff_validate_seasons(entries, num, count);
            if (error == ND_TARIFF_ERR_COUNT || error == ND_TARIFF_ERR_EMPTY) {
                return -DAR_TIME_ZONE_EXCEED;
            }
            if (error != ND_TARIFF_VALID) {
                return -DAR_RW_REJECT;
            }
            if (oad == 0x4015u) {
                backup_param(instance, port, 0x40150200u, BeforSet_SeasonT, 114);
            }
            tariff_fill_tail(buffer, num, ND_TARIFF_MAX_SEASONS);
            set_param_bytes(port, addr, buffer, 3 * ND_TARIFF_MAX_SEASONS);
        } else {
            if (p[0] != TYPE_structure || p[1] != 3 || p[3] == 0
                || p[3] > 12 || p[5] == 0
                || p[5] > nd_calendar_days_in_month(p[3], 2001)
                || p[7] == 0 || p[7] > ND_TARIFF_MAX_DAY_TABLES) {
                return -DAR_RW_REJECT;
            }
            if (oad == 0x4015u) {
                backup_param(instance, port, 0x40150200u, BeforSet_SeasonT, 114);
            }
            p += 3;
            buffer[0] = *p++;
            p++;
            buffer[1] = *p++;
            p++;
            buffer[2] = *p++;
            get_param_bytes(port, SeasonDay_Para, &num, 1);
            if (num > ND_TARIFF_MAX_SEASONS) {
                num = ND_TARIFF_MAX_SEASONS;
            }
            for (i = 0; i < num; i++) {
                get_param_bytes(port, (uint16_t)(addr + i), temp, 3);
                if (buffer[0] == temp[0] && buffer[1] == temp[1]
                    && buffer[2] != temp[2]) {
                    return -DAR_RW_REJECT;
                }
            }
            set_param_bytes(port, (uint16_t)(addr + (index - 1)), buffer, 3);
        }
        record_event_simple(instance, SeasonTabWrS);
    } else {
        if (index > ND_TARIFF_MAX_DAY_TABLES || index == 0) {
            return -DAR_RW_REJECT;
        }
        if (oad == 0x4016u && nd_mbase_factor_mode(m) == false) {
            return -DAR_RW_REJECT;
        }
        addr = (oad == 0x4016u) ? Day_Table00 : Day_Table10;
        p++;
        num = *p++;
        if (num > ND_TARIFF_MAX_PERIODS) {
            return -DAR_DAY_INTERVAL_EXCEED;
        }
        if (num == 0) {
            return -DAR_OTHERS_ERROR;
        }
        for (i = 0; i < num; i++) {
            const uint8_t *e = p + i * 8;

            if (e[0] != TYPE_structure || e[1] != 3 || e[2] != TYPE_unsigned
                || e[4] != TYPE_unsigned || e[6] != TYPE_unsigned
                || e[3] > 23 || e[5] > 59 || e[7] == 0
                || e[7] > ND_TARIFF_MAX_FEES) {
                return (e[7] > ND_TARIFF_MAX_FEES)
                           ? -DAR_TARIFF_NUM_EXCEED : -DAR_RW_REJECT;
            }
        }
        tariff_parse_entries(p, num, buffer, entries);
        p += (uint16_t)(num * 8);
        if (tariff_flow_ok(buffer, num, 1) < 0) {
            return -DAR_RW_REJECT;
        }
        get_param_bytes(port, (uint16_t)(SeasonDay_Para + 3), &count, 1);
        error = nd_tariff_validate_periods(entries, num, count);
        if (error == ND_TARIFF_ERR_VALUE) {
            return -DAR_TARIFF_NUM_EXCEED;
        }
        if (error == ND_TARIFF_ERR_COUNT || error == ND_TARIFF_ERR_EMPTY) {
            return -DAR_DAY_INTERVAL_EXCEED;
        }
        if (error != ND_TARIFF_VALID) {
            return -DAR_RW_REJECT;
        }
        tariff_fill_tail(buffer, num, ND_TARIFF_MAX_PERIODS);
        if (oad == 0x4017u) {
            backup_param(instance, port, id, BeforSet_DayTab, 114);
            store_oad_record(port, Set_DayTab_Oad, id);
        }
        set_param_bytes(port, (uint16_t)(addr + (index - 1)), buffer, 42);
        record_event_simple(instance, DayTabWrS);
    }
    nd_mbase_Fee(m) |= F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
    return (int)(p - buf);
}

static int set_4116_balance(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t *p = buf;
    uint8_t index = (uint8_t)(id & 0xFFu);
    uint8_t temp[20] = { 0 };
    uint8_t i, num;

    if (index > 3) {
        return -DAR_RW_REJECT;
    }
    nd_sg698_read_oad(instance, 0x41160200, temp, 20);
    set_param_bytes(port, BeforSet_Balance, temp, 20);
    if (index == 0) {
        if (p[1] > 0x03) {
            return -DAR_RW_REJECT;
        }
        num = p[1];
        p += 2;
    } else {
        num = 1;
    }
    for (i = 0; i < num; i++) {
        uint8_t pair[2];
        uint8_t day = p[3];
        uint8_t mon = p[5];
        uint16_t s_index;

        p += 6;
        if (day == 99) {
            if (mon != 99) {
                return -DAR_OTHERS_ERROR;
            }
        } else if (day == 0 || day > 28 || mon > 23 || mon == 99) {
            return -DAR_OTHERS_ERROR;
        }
        pair[0] = day;
        pair[1] = mon;
        s_index = (uint16_t)(Balance_Time
                             + (index == 0 ? i : index - 1));
        set_param_bytes(port, s_index, pair, 2);
        if (index == 0) {
            memset(pair, 0xAA, 2);
            get_param_bytes(port, s_index, pair, 2);
        }
        if ((index == 0 && i == 0) || index == 1) {
            if (pair[0] != temp[5] || pair[1] != temp[7]) {
                nd_mbase_first_MbillDay_flag(m) = 0x5A;
                record_event_simple(instance, BillFreeze);
            }
        }
    }
    record_event_simple(instance, BillDayWrS);
    return (int)(p - buf);
}

int nd_obj_set_parameter(void *ctx, const nd_obj_row_t *row,
                         const nd_dl698_object_req_t *req,
                         nd_dl698_object_rsp_t *rsp)
{
    uint8_t *p;
    uint16_t oad;
    uint8_t attribute, index;
    int len;

    (void)row;
    (void)rsp;
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    p = (uint8_t *)req->data;
    len = general_set_4_para(ctx, req->oad, p, req->data_len);
    if (len != 0) {
        return len;
    }
    oad = (uint16_t)((req->oad & 0xFFFF0000u) >> 16);
    index = (uint8_t)(req->oad & 0xFFu);
    attribute = (uint8_t)((req->oad & 0x00001F00u) >> 8);
    switch (oad) {
    case 0x4000:
        if (attribute == 0x02) {
            return set_4000_time(ctx, req->oad, p);
        }
        if (attribute == 0x05) {
            return set_4000_limit(ctx, req->oad, p);
        }
        return -DAR_RW_REJECT;
    case 0x4001:
        return set_4001_address(ctx, req->oad, p);
    case 0x4004:
        return set_4004_location(ctx, req->oad, p);
    case 0x4007:
        return set_4007_lcd(ctx, req->oad, p);
    case 0x400C: {
        if (index > 5) {
            return -DAR_OTHERS_ERROR;
        }
        uint8_t first = index ? (uint8_t)(index - 1) : 0;
        uint8_t n = index ? 1 : 5;
        void *port = stategrid_resource_port((stategrid_context_t *)ctx);

        if (index == 0) {
            p += 2;
        }
        for (uint8_t i = 0; i < n; i++) {
            int dar = check_data_400c(p, (uint8_t)(first + i));

            if (dar != 0) {
                return -dar;
            }
            p++;
            set_param_bytes(port,
                            (uint16_t)(SeasonDay_Para + first + i), p, 1);
            p++;
        }
        nd_mbase_Fee(nd_mb_mbase(ctx)) |=
            F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
        return (int)(p - (uint8_t *)req->data);
    }
    case 0x4011:
        return set_4011_holiday(ctx, req->oad, p);
    case 0x4014:
    case 0x4015:
    case 0x4016:
    case 0x4017:
        return set_tariff_table(ctx, req->oad, p);
    case 0x4112: {
        if (*p != 4) {
            return -DAR_TYPE_NOT_MATCH;
        }
        void *port = stategrid_resource_port((stategrid_context_t *)ctx);
        struct mbase_control_block_t *m = nd_mb_mbase(ctx);

        backup_param(ctx, port, req->oad, BeforSet_ActCom, 3);
        nd_mbase_active_energy_cal_word(m) = *(p + 2);
        set_static_bytes(port, nd_mb_offset_active_energy_cal_word(),
                         (uint8_t *)&nd_mbase_active_energy_cal_word(m), 1);
        record_event_simple(ctx, ActCombWrS);
        return 0;
    }
    case 0x4116:
        return set_4116_balance(ctx, req->oad, p);
    case 0x4300:
        return set4300(ctx, req->oad, p, req->data_len);
    default:
        return -DAR_RW_REJECT;
    }
}

/* ----------------------------------------------------------- control SET */

int nd_obj_set_control(void *ctx, const nd_obj_row_t *row,
                       const nd_dl698_object_req_t *req,
                       nd_dl698_object_rsp_t *rsp)
{
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    uint8_t *p = (uint8_t *)req->data;
    uint16_t oad = (uint16_t)(req->oad >> 16);
    uint8_t index = (uint8_t)(req->oad & 0xFFu);
    uint8_t attribute = (uint8_t)((req->oad & 0x00001F00u) >> 8);

    (void)row;
    (void)rsp;
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    if (oad != 0x8000 || attribute != 0x02) {
        return -DAR_RW_REJECT;
    }
    if (index == 0x01) {
        p++;
        set_param_bytes(port, ImaxProtectValue, p, 4);
        nd_mbase_I_Prot(m) = buf_to_uint32_msb(p);
        p += 4;
        return (int)(p - (uint8_t *)req->data);
    }
    if (index == 0x00) {
        p += 3;
        set_param_bytes(port, ImaxProtectValue, p, 4);
        nd_mbase_I_Prot(m) = buf_to_uint32_msb(p);
        p += 5;
    } else if (index == 0x02) {
        p++;
    } else {
        return -DAR_RW_REJECT;
    }
    set_param_bytes(port, ImaxProtectTime, p, 2);
    nd_mbase_Prot_time(m) = buf_to_uint16_msb(p);
    if (nd_mbase_imaxmin(m) > 0) {
        nd_mbase_imaxmin(m) = nd_mbase_Prot_time(m) * 60;
    }
    p += 2;
    return (int)(p - (uint8_t *)req->data);
}

/* ------------------------------------------------------------ other SET */

static int set_f10103xx(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t index = (uint8_t)(id & 0xFFu);
    uint8_t count, maxnum, i;
    uint8_t tempbuf[SecurityMode_EXData_LEN] = { 0 };
    uint8_t *Ptmp = tempbuf;

    if (!nd_mb_valid(instance)) {
        return -DAR_OTHERS_ERROR;
    }
    maxnum = (uint8_t)((SecurityMode_EXData_LEN - 1) / 4);
    if (index > maxnum) {
        return -DAR_BUFFER_OVERFLOW;
    }
    if (index == 0) {
        count = p[1];
        if (p[0] != TYPE_array || count > maxnum) {
            return -DAR_OTHERS_ERROR;
        }
        p += 2;
        *Ptmp++ = count;
        for (i = 0; i < count; i++) {
            if (p[0] != TYPE_structure || p[1] != 2 || p[2] != TYPE_OI
                || p[5] != TYPE_long_unsigned) {
                return -DAR_OTHERS_ERROR;
            }
            *Ptmp++ = p[4];
            *Ptmp++ = p[3];
            *Ptmp++ = p[7];
            *Ptmp++ = p[6];
            p += 8;
        }
        set_param_bytes(port, SecurityMode_EXData, tempbuf,
                        SecurityMode_EXData_LEN);
    } else {
        if (p[0] != TYPE_structure || p[1] != 2 || p[2] != TYPE_OI
            || p[5] != TYPE_long_unsigned) {
            return -DAR_OTHERS_ERROR;
        }
        get_param_bytes(port, SecurityMode_EXData, tempbuf,
                        SecurityMode_EXData_LEN);
        uint8_t *q = &tempbuf[1 + (index - 1) * 4];
        q[0] = p[4];
        q[1] = p[3];
        q[2] = p[7];
        q[3] = p[6];
        set_param_bytes(port, SecurityMode_EXData, tempbuf,
                        SecurityMode_EXData_LEN);
    }
    return (int)(p - buf);
}

int nd_obj_set_other(void *ctx, const nd_obj_row_t *row,
                     const nd_dl698_object_req_t *req,
                     nd_dl698_object_rsp_t *rsp)
{
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    uint8_t *p = (uint8_t *)req->data;
    uint16_t oad = (uint16_t)(req->oad >> 16);
    uint8_t index = (uint8_t)(req->oad & 0xFFu);
    uint8_t attribute = (uint8_t)((req->oad & 0x00001F00u) >> 8);
    uint8_t i, num = 0, tempbuf = 0;
    uint16_t len = 0, displayid;
    uint32_t displayoad1 = 0, displayoad2 = 0;

    (void)row;
    (void)rsp;
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    switch (oad) {
    case 0xF100:
        if (attribute == 0x0E) {
            set_param_bytes(port, IrAuthenTime, p + 1, 4);
            return 5;
        }
        if ((attribute >= 2 && attribute <= 8)
            || (attribute >= 15 && attribute <= 21)) {
            return -DAR_RW_REJECT;
        }
        break;
    case 0xF101:
        if (attribute == 0x02) {
            if (nd_mbase_factor_mode(m) == false) {
                return -DAR_RW_REJECT;
            }
            p++;
            set_param_bytes(port, SecurityMode_En, p, 1);
            p++;
            return (int)(p - (uint8_t *)req->data);
        }
        if (attribute == 0x03) {
            return set_f10103xx(ctx, req->oad, (uint8_t *)req->data);
        }
        break;
    case 0xF300:
    case 0xF301:
        switch (attribute) {
        case 0x02:
            if (index == 0) {
                num = p[1];
                p += 2;
            } else {
                num = 1;
            }
            for (i = 0; i < num; i++) {
                p += 3;
                len = (*p++ == 0) ? 4 : 8;
                displayoad1 = buf_to_uint32_msb(p);
                p += 4;
                if (len == 8) {
                    p++;
                    displayoad2 = buf_to_uint32_msb(p);
                    p += 4;
                }
                p++;
                displayid = display_oad_to_id((unsigned char *)&displayoad1,
                                              (unsigned char *)&displayoad2,
                                              *p++, (unsigned char)len);
                if (displayid == 0) {
                    return -DAR_OTHERS_ERROR;
                }
                set_param_bytes(port,
                    (uint16_t)((oad == 0xF300 ? AutoDisplayList : KeyDisplayList)
                               + (index > 0 ? (index - 1) : i)),
                    (uint8_t *)&displayid, 2);
            }
            return (int)(p - (uint8_t *)req->data);
        case 0x04:
            if (index == 0x00 || index == 0x02) {
                return -DAR_RW_REJECT;
            }
            if (index == 0x01) {
                uint8_t *count = (oad == 0xF300)
                    ? &m->lcd_autodis_list_num : &m->lcd_keydis_list_num;
                p++;
                if (p[0] > 99) {
                    return -DAR_RW_REJECT;
                }
                *count = *p++;
                set_static_bytes(port, oad == 0xF300
                    ? nd_mb_offset_lcd_autodis_list_num()
                    : nd_mb_offset_lcd_keydis_list_num(), count, 1);
                return (int)(p - (uint8_t *)req->data);
            }
            return -DAR_OTHERS_ERROR;
        case 0x03: {
            uint16_t *keep = (oad == 0xF300)
                ? &m->lcd_autodis_keep_sec : &m->lcd_keydis_keep_sec;
            if (index != 0x00 && index != 0x01) {
                return -DAR_OTHERS_ERROR;
            }
            p++;
            if (oad == 0xF300) {
                displayid = buf_to_uint16_msb(p);
                if (displayid < 5 || displayid > 20) {
                    return -DAR_BUFFER_OVERFLOW;
                }
            }
            *keep = buf_to_uint16_msb(p);
            set_static_bytes(port, oad == 0xF300
                ? nd_mb_offset_lcd_autodis_keep_sec()
                : nd_mb_offset_lcd_keydis_keep_sec(), (uint8_t *)keep, 2);
            p += 2;
            return (int)(p - (uint8_t *)req->data);
        }
        default:
            return -DAR_OTHERS_ERROR;
        }
    case 0xFFFF:
        if (attribute == 0x02) {
            tempbuf = *p++;
            if ((tempbuf == 0xAA
                 && nd_mbase_CoverOpenS_status(m) == ND_SG_EVENT_SET)
                || tempbuf == 0xFB) {
                nd_mbase_factor_mode(m) = true;
            } else if (tempbuf == 0x00) {
                nd_mbase_factor_mode(m) = false;
            } else {
                return -DAR_OTHERS_ERROR;
            }
            set_static_bytes(port, nd_mb_offset_factor_mode(),
                             (uint8_t *)&m->factor_mode,
                             sizeof(m->factor_mode));
            return (int)(p - (uint8_t *)req->data);
        }
        break;
    default:
        break;
    }
    return -DAR_RW_REJECT;
}

/* ------------------------------------------------------ parameter ACTION */

static int action_4000_broadcast(void *instance, uint32_t id,
                                 const nd_dl698_object_req_t *req,
                                 nd_dl698_object_rsp_t *rsp)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t *p = (uint8_t *)req->data;
    uint8_t timer_set[7], timer[7], time_js[7], i;
    uint8_t tmpbuf[3] = { 0 };
    uint16_t temp = 0;
    uint32_t Temp32A, Temp32B, Temp32C;

    (void)id;
    rsp->no_reply = 1;
    if (SA_TYPE_GENERAL == SA_TYPE(req->sa)) {
        return -DAR_OTHERS_ERROR;
    }
    if (0x1C != *p++) {
        return -DAR_TYPE_NOT_MATCH;
    }
    int secured = (req->security_choice == 0x01);
    if (req->security_choice == 0x00
        || (secured && req->verification_choice != AUTH_SID_MAC)) {
        return -DAR_UNAUTHORIZED;
    }
    timer_set[6] = 0;
    timer_set[0] = p[3];
    timer_set[1] = p[2];
    timer_set[2] = (uint8_t)((((uint16_t)p[0] << 8) | p[1]) - 2000u);
    timer_set[3] = p[4];
    timer_set[4] = p[5];
    timer_set[5] = p[6];
    if (Time_Format_Check(&timer_set[3]) || Date_Format_Check(timer_set)) {
        return -DAR_OTHERS_ERROR;
    }
    if (!secured && (nd_mbase_boardadjtime(m) == 0xAA)) {
        return -DAR_OTHERS_ERROR;
    }
    rtc_get_from_tm(instance, timer);
    temp = (uint16_t)(((uint16_t)timer[6] << 8) + timer[5]);
    timer[5] = (uint8_t)(temp - 2000);
    Temp32A = GetTotalSec(timer);
    timer_set[0] = p[6];
    timer_set[1] = p[5];
    timer_set[2] = p[4];
    timer_set[3] = p[3];
    timer_set[4] = p[2];
    temp = buf_to_uint16_msb(p);
    if (temp >= 2100 || temp < 2000) {
        return -DAR_OTHERS_ERROR;
    }
    timer_set[5] = (uint8_t)(temp - 2000);
    Temp32B = GetTotalSec(timer_set);
    Temp32C = (Temp32A >= Temp32B) ? Temp32A - Temp32B : Temp32B - Temp32A;
    if (Temp32C < nd_mbase_Limit_T_Min(m)) {
        return -DAR_OTHERS_ERROR;
    }
    if (!secured) {
        if (Temp32C > nd_mbase_Limit_T_Max(m)) {
            get_param_bytes(port, LastBroadcastTimeERR, tmpbuf, 3);
            struct tm *now = nd_sg_profile_time_mut((stategrid_context_t *)instance);
            if (tmpbuf[0] != (uint8_t)now->tm_year
                || tmpbuf[1] != (uint8_t)now->tm_mon
                || tmpbuf[2] != (uint8_t)now->tm_mday) {
                tmpbuf[0] = (uint8_t)now->tm_year;
                tmpbuf[1] = (uint8_t)now->tm_mon;
                tmpbuf[2] = (uint8_t)now->tm_mday;
                set_param_bytes(port, LastBroadcastTimeERR, tmpbuf, 3);
                nd_mbase_RTCErrS_status(m) = 1;
            }
            return -DAR_OTHERS_ERROR;
        }
        if (timer_set[3] != timer[3]) {
            return -DAR_OTHERS_ERROR;
        }
        uint32_t lo = Temp32A < Temp32B ? Temp32A : Temp32B;
        uint32_t hi = Temp32A < Temp32B ? Temp32B : Temp32A;
        for (i = 0; i < 3; i++) {
            get_param_bytes(port, (uint16_t)(Balance_Time + i), time_js, 2);
            time_js[2] = time_js[1];
            time_js[3] = time_js[0];
            time_js[0] = 0;
            time_js[1] = 0;
            time_js[4] = timer[4];
            time_js[5] = timer[5];
            Temp32C = GetTotalSec(time_js);
            if (Temp32C >= lo && Temp32C <= hi) {
                return -DAR_OTHERS_ERROR;
            }
        }
        nd_mbase_boardadjtime(m) = 0xAA;
    }
    return rtc_finish_set(instance, p, timer, BroadcastTimeS, 0);
}

int nd_obj_action_parameter(void *ctx, const nd_obj_row_t *row,
                            const nd_dl698_object_req_t *req,
                            nd_dl698_object_rsp_t *rsp)
{
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    uint16_t oad;
    uint8_t method;
    uint8_t *p = (uint8_t *)req->data;
    uint8_t *start = p;
    int ret;

    (void)row;
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    oad = (uint16_t)(req->oad >> 16);
    method = (uint8_t)((req->oad >> 8) & 0xFFu);
    if (oad == 0x4000) {
        if (method == 127) {
            return action_4000_broadcast(ctx, req->oad, req, rsp);
        }
        return -DAR_OBJECT_UNDEF;
    }
    if (oad != 0x4300) {
        return -DAR_OBJECT_UNDEF;
    }
    int factory = nd_mbase_factor_mode(m);
    if (method == 0x04) {
        if (!factory) {
            return -DAR_UNAUTHORIZED;
        }
        ret = para_init(ctx);
        if (ret < 0 || meter_clr(ctx) == 0) {
            return -DAR_OTHERS_ERROR;
        }
        p += 7;
        return (int)(p - start);
    }
    if (method == 0x03 || method == 0x05) {
        if ((method == 0x05 || !factory)
            && (req->time_tag_valid != 1 || req->time_tag[0] == 0)) {
            return -DAR_TIME_TAG_INVALID;
        }
        if (method == 0x05) {
            (void)event_clear_omd_add(ctx, req->oad, 0);
            nd_mbase_flag_event_clear(m) = 0x5A;
            (void)event_clr(ctx);
            p++;
            record_event_simple(ctx, EventClrS);
            return (int)(p - start);
        }
        if (!factory) {
            if (nd_mbase_key_state(m) == false) {
                return -DAR_UNAUTHORIZED;
            }
            record_event_simple(ctx, MeterClrS);
        }
        if (meter_clr(ctx) == 0) {
            return -DAR_OTHERS_ERROR;
        }
        p++;
        return (int)(p - start);
    }
    return -DAR_OBJECT_UNDEF;
}

/* ---------------------------------------------------------- control ACT */

static int relay_time_tag_ok(void *instance, const nd_dl698_object_req_t *req)
{
    if (req->time_tag_valid != 1 || req->time_tag[0] == 0) {
        if (nd_mbase_factor_mode(nd_mb_mbase(instance)) == false) {
            return 0;
        }
    }
    return 1;
}

static uint32_t abs_u32(int32_t value)
{
    return value < 0 ? (uint32_t)(-value) : (uint32_t)value;
}

int nd_obj_action_control(void *ctx, const nd_obj_row_t *row,
                          const nd_dl698_object_req_t *req,
                          nd_dl698_object_rsp_t *rsp)
{
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    uint8_t *p = (uint8_t *)req->data;
    uint8_t method, relayon_type = 0, password[8] = { 0 };
    uint8_t password_des[8] = { 0 };
    uint16_t oad;
    uint32_t OI, Alarm_min = 0;

    (void)row;
    (void)rsp;
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    oad = (uint16_t)(req->oad >> 16);
    method = (uint8_t)((req->oad >> 8) & 0xFFu);
    if (oad == 0x8000) {
        if (method != 0x83
            && nd_mbase_mac_suspend_state(m) == true) {
            nd_mbase_cmd_errstate(m) = 0x8000;
            nd_mbase_cmd_dostate(m) = 0;
            return -DAR_METER_SUSPEND;
        }
        if (method < 0x7F || method > 0x83) {
            return -DAR_RW_REJECT;
        }
    } else if (oad == 0x8001) {
        if (nd_mbase_mac_suspend_state(m) == true) {
            nd_mbase_cmd_errstate(m) = 0x8000;
            return -DAR_METER_SUSPEND;
        }
        if (method != 0x7F && method != 0x80) {
            return -DAR_RW_REJECT;
        }
    } else {
        return -DAR_RW_REJECT;
    }
    if (!relay_time_tag_ok(ctx, req)) {
        return -DAR_TIME_TAG_INVALID;
    }
    if (oad == 0x8001) {
        if (method == 0x7F) {
            uint8_t sta = nd_mbase_sta(m);

            nd_mbase_alarmmin(m) = 0;
            nd_mbase_imaxmin(m) = 0;
            nd_mbase_limitmin(m) = 0;
            sta |= F_RemoteRelayOn;
            if (nd_mbase_metertype(m)
                & (F_RelayonAuto_En + F_ExternRelay_En)) {
                sta |= F_RemoteRelayOnDirect;
                sta &= (uint8_t)~F_RemoteRelayOnAllow;
            } else if (sta
                       & (F_RemoteRelayOff + F_RemoteGaoJing1
                          + F_RemoteGaoJing0)) {
                sta |= F_RemoteRelayOnAllow;
            }
            sta &= (uint8_t)~(F_RemoteRelayOff + F_RemoteGaoJing1
                              + F_RemoteGaoJing0);
            nd_mbase_sta(m) = sta;
            nd_mbase_cmd_errstate(m) = 0;
            nd_mbase_cmd_dostate(m) = 0x0080;
        } else {
            nd_mbase_sta(m) &= (uint8_t)~F_RemoteRelayOn;
            nd_mbase_cmd_errstate(m) = 0;
            nd_mbase_cmd_dostate(m) = 0x0040;
        }
        save_relay_state((stategrid_context_t *)ctx);
        return 1;
    }
    if (method == 0x7F) {
        uint8_t sta = nd_mbase_sta(m);
        nd_mbase_sta(m) = (uint8_t)(sta | F_RemoteAlarm);
        nd_mbase_cmd_errstate(m) = 0;
        nd_mbase_cmd_dostate(m) = 0x0020;
        return 1;
    }
    if (method == 0x80) {
        uint8_t sta = nd_mbase_sta(m);
        nd_mbase_sta(m) = (uint8_t)(sta & (uint8_t)~F_RemoteAlarm);
        nd_mbase_cmd_errstate(m) = 0;
        nd_mbase_cmd_dostate(m) = 0x0010;
        return 1;
    }
    if (method == 0x81) {
        nd_mbase_cmd_dostate(m) = 0;
    }
    p += 5;
    OI = buf_to_uint32_msb(p);
    p += 5;
    if (OI != 0xF2050201u) {
        return -DAR_OTHERS_ERROR;
    }
    if (method == 0x81) {
        uint8_t sta;

        Alarm_min = (uint32_t)(*p) * 60u;
        p += 2;
        uint32_t limitmin = (uint32_t)buf_to_uint16_msb(p) * 60u;
        nd_mbase_limitmin(m) = limitmin;
        p += 3;
        relayon_type = *p++;
        sta = nd_mbase_sta(m);
        if (sta & F_RemoteRelayOn) {
            nd_mbase_cmd_errstate(m) = (limitmin == 0) ? 0x0400 : 0x0200;
            return -DAR_OTHERS_ERROR;
        }
        if (limitmin == 0) {
            if (sta
                & (F_RemoteRelayOff + F_RemoteRelayOnAllow
                   + F_RemoteGaoJing0 + F_RemoteGaoJing1)) {
                Alarm_min = 0;
            }
            sta |= F_RemoteRelayOff;
            sta &= (uint8_t)~F_RemoteRelayOnAllow;
            nd_mbase_cmd_dostate(m) = (Alarm_min == 0) ? 0x2000 : 0x1000;
        } else {
            if (sta & (F_RemoteRelayOff + F_RemoteRelayOnAllow)) {
                nd_mbase_cmd_errstate(m) = 0x0080;
                return -DAR_OTHERS_ERROR;
            }
            Alarm_min = 0;
            sta &= (uint8_t)~(F_RemoteGaoJing1 + F_RemoteGaoJing0);
            if (relayon_type == 0) {
                sta |= F_RemoteGaoJing1;
            } else if (relayon_type == 1) {
                sta |= F_RemoteGaoJing0;
            }
            nd_mbase_cmd_dostate(m) = 0x0800;
        }
        nd_mbase_sta(m) = sta;
        nd_mbase_alarmmin(m) = Alarm_min;
        get_param_bytes(port, ImaxProtectValue, password, 4);
        nd_mbase_I_Prot(m) = buf_to_uint32_msb(password);
        get_param_bytes(port, ImaxProtectTime, password, 2);
        nd_mbase_Prot_time(m) = buf_to_uint16_msb(password);
        if ((abs_u32(nd_mbase_current_l(m))
             > (nd_mbase_I_Prot(m) / 10u))
            && (nd_mbase_I_Prot(m) != 0)) {
            nd_mbase_imaxmin(m) = nd_mbase_Prot_time(m) * 60u;
            if (nd_mbase_cmd_dostate(m) != 0x1000) {
                nd_mbase_cmd_dostate(m) = 0x0400;
            }
        } else {
            nd_mbase_imaxmin(m) = 0;
        }
    } else {
        if (method == 0x83) {
            uint8_t errs = nd_mbase_password_err_cnt(m);

            memcpy(password, p + 3, 8);
            get_param_bytes(port, Meter_Password, password_des, 8);
            if (mem_compare(password_des, password, 8) != 0 || errs >= 3) {
                if (errs < 3) {
                    nd_mbase_password_err_cnt(m) = (uint8_t)(errs + 1);
                }
                nd_mbase_cmd_errstate(m) = 0x2000;
                nd_mbase_cmd_dostate(m) = 0;
                return -DAR_UNAUTHORIZED;
            }
            nd_mbase_password_err_cnt(m) = 0;
        }
        uint8_t sta = nd_mbase_sta(m);
        if (*p == 0) {
            sta |= F_RemoteRelayOnAllow;
            nd_mbase_cmd_dostate(m) = 0x4000;
        } else {
            sta |= F_RemoteRelayOnDirect;
            sta &= (uint8_t)~F_RemoteRelayOnAllow;
            nd_mbase_cmd_dostate(m) = 0x8000;
        }
        sta &= (uint8_t)~(F_RemoteGaoJing0 + F_RemoteGaoJing1);
        p++;
        if (method == 0x83) {
            p += 10;
        }
        sta &= (uint8_t)~F_RemoteRelayOff;
        nd_mbase_sta(m) = sta;
        nd_mbase_imaxmin(m) = 0;
        nd_mbase_alarmmin(m) = 0;
    }
    nd_mbase_cmd_errstate(m) = 0;
    nd_mbase_relay_do(m) = 0xA5;
    save_relay_state((stategrid_context_t *)ctx);
    return (int)(p - (uint8_t *)req->data);
}

/* ------------------------------------------------------------ other ACT */

static void xor_data(uint8_t *a, uint8_t *b, uint16_t num)
{
    for (uint16_t i = 0; i < num; i++) {
        a[i] ^= b[i];
    }
}

static int action_file(void *instance, uint8_t *inbuf, uint8_t *outbuf)
{
    uint8_t BufA[16], RnBuf[64];
    uint8_t *RtBuf = outbuf;
    uint8_t *p = inbuf;
    uint8_t i, result;
    uint16_t cc16 = 0;
    uint32_t cc32;
    const uint8_t *flash;

    if (!nd_mb_valid(instance)) {
        return -DAR_OTHERS_ERROR;
    }
    uint16_t plen = buf_to_uint16_msb(p + 17);
    if (!plen || plen > 2000 || (plen & 63u) != 0 || p[3] != 0) {
        return -DAR_RW_REJECT;
    }
    if (p[7] || p[12]) {
        return -DAR_ADDRESS_ABNORMAL;
    }
    result = p[5];
    for (i = 0; i < 3; i++) {
        uint8_t *ptr = (i == 0) ? BufA : (i == 1) ? RnBuf : RtBuf;
        cc16 = (i == 0) ? 16 : (i == 1) ? 64 : plen;
        cc32 = (i == 0) ? buf_to_uint32_msb(p + 7) : buf_to_uint32_msb(p + 12);
        if (cc32 > 0x03FFFFu) {
            return -DAR_ADDRESS_ABNORMAL;
        }
        flash = (const uint8_t *)(uintptr_t)cc32;
        if (cc32 + cc16 > 0x03FFFFu) {
            uint32_t boundary = (cc32 + cc16 > 0x040000u)
                                    ? 0x040000u : 0x03FFFFu;
            memset(ptr, 0, cc16);
            memcpy(ptr, flash, boundary - cc32);
            ptr[boundary - cc32] = 0x80;
        } else {
            memcpy(ptr, flash, cc16);
        }
    }
    xor_data(BufA, BufA + 8, 8);
    for (i = 1; i < 4; i++) {
        xor_data(RnBuf, RnBuf + 16 * i, 16);
    }
    cc16 = (uint16_t)(plen / 4);
    for (i = 1; i < 4; i++) {
        xor_data(RtBuf, RtBuf + cc16 * i, cc16);
    }
    return (int)software_esam_check(instance, BufA, RnBuf, RtBuf, result,
                                    cc16, outbuf);
}

static uint8_t *f101_base(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *base = nd_sg_profile_scratch(instance);

    base[0] = 0;
    get_param_bytes(port, SecurityMode_EXData, base, SecurityMode_EXData_LEN);
    return base;
}

static void f101_security_save(void *instance, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    set_param_bytes(port, SecurityMode_EXData, buf, SecurityMode_EXData_LEN);
}

static uint8_t *f101_entry_find(uint8_t *entries, uint8_t count, uint16_t oi)
{
    for (uint8_t i = 0; i < count; i++, entries += 4) {
        uint16_t value = (uint16_t)(entries[0] | ((uint16_t)entries[1] << 8));
        if (value == oi) {
            return entries;
        }
    }
    return NULL;
}

static int f101_m127(void *instance, uint8_t *buf)
{
    uint8_t count;
    uint16_t obj_oi, obj_right;
    uint8_t *base, *ptr;

    if (!nd_mb_valid(instance)) {
        return -DAR_OTHERS_ERROR;
    }
    if (buf[0] != TYPE_structure || buf[1] != 2) {
        return -DAR_OTHERS_ERROR;
    }
    if (buf[2] != TYPE_OI || buf[5] != TYPE_long_unsigned) {
        return -DAR_OTHERS_ERROR;
    }
    obj_oi = buf_to_uint16_msb(buf + 3);
    obj_right = buf_to_uint16_msb(buf + 6);
    base = f101_base(instance);
    count = base[0];
    if (count >= (uint8_t)((SecurityMode_EXData_LEN - 1) / 4)) {
        return -DAR_OTHERS_ERROR;
    }
    ptr = f101_entry_find(base + 1, count, obj_oi);
    if (ptr != NULL) {
        if (buf_to_uint16_lsb(ptr + 2) == obj_right) {
            return 6;
        }
        memcpy(ptr + 2, (uint8_t *)&obj_right, 2);
    } else {
        ptr = base + 1 + count * 4;
        memcpy(ptr, (uint8_t *)&obj_oi, 2);
        memcpy(ptr + 2, (uint8_t *)&obj_right, 2);
        base[0] = (uint8_t)(count + 1);
    }
    f101_security_save(instance, base);
    return 6;
}

static int f101_m128(void *instance, uint8_t *buf)
{
    uint8_t count;
    uint16_t oi;
    uint8_t *base, *ptr;

    if (!nd_mb_valid(instance)) {
        return -DAR_OTHERS_ERROR;
    }
    if (buf[0] != TYPE_OI) {
        return -DAR_OTHERS_ERROR;
    }
    oi = buf_to_uint16_msb(buf + 1);
    base = f101_base(instance);
    count = base[0];
    if (count == 0 || count > (uint8_t)((SecurityMode_EXData_LEN - 1) / 4)) {
        return -DAR_OTHERS_ERROR;
    }
    ptr = f101_entry_find(base + 1, count, oi);
    if (ptr == NULL) {
        return -DAR_OTHERS_ERROR;
    }
    {
        size_t move_len = (size_t)(base + SecurityMode_EXData_LEN - ptr);
        base[0]--;
        if (move_len > 4u) {
            memmove(ptr, ptr + 4, move_len - 4u);
        }
        memset(base + SecurityMode_EXData_LEN - 4, 0, 4);
    }
    f101_security_save(instance, base);
    return 3;
}

static int f101_m129(void *instance, uint8_t *buf)
{
    uint8_t *p = buf;
    uint8_t count, num, write_flag;
    uint16_t obj_oi, obj_right;
    uint8_t *base, *ptr;

    if (!nd_mb_valid(instance)) {
        return -DAR_OTHERS_ERROR;
    }
    if (p[0] != TYPE_array) {
        return -DAR_OTHERS_ERROR;
    }
    p++;
    base = f101_base(instance);
    num = *p++;
    count = base[0];
    write_flag = 0;
    if (count > (uint8_t)((SecurityMode_EXData_LEN - 1) / 4)) {
        return -DAR_OTHERS_ERROR;
    }
    while (num--) {
        p += 2;
        if (p[0] != TYPE_OI || p[3] != TYPE_long_unsigned) {
            return -DAR_OTHERS_ERROR;
        }
        obj_oi = buf_to_uint16_msb(p + 1);
        p += 4;
        obj_right = buf_to_uint16_msb(p);
        p += 2;
        ptr = f101_entry_find(base + 1, count, obj_oi);
        if (ptr != NULL) {
            if (buf_to_uint16_lsb(ptr + 2) != obj_right) {
                memcpy(ptr + 2, (uint8_t *)&obj_right, 2);
                write_flag = 1;
            }
        } else {
            count++;
            if (count > (uint8_t)((SecurityMode_EXData_LEN - 1) / 4)) {
                return -DAR_OTHERS_ERROR;
            }
            ptr = base + 1 + (count - 1) * 4;
            memcpy(ptr, (uint8_t *)&obj_oi, 2);
            memcpy(ptr + 2, (uint8_t *)&obj_right, 2);
            write_flag = 1;
        }
    }
    if (write_flag == 1) {
        base[0] = count;
        f101_security_save(instance, base);
    }
    return (int)(p - buf);
}

static int connect_failure(void *instance, uint8_t *req_buf,
                           nd_dl698_object_rsp_t *rsp)
{
    const nd_dl698_object_req_t *req = rsp->req;
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t client_index, temp[7];
    uint8_t *p_req = req_buf;
    uint8_t *p_res = &rsp->data[rsp->length];
    uint8_t channel = 0;

    if (req->channel < FR_698_CHL_NUM) {
        channel = req->channel;
    }
    if (*p_req++ != 0) {
        return -DAR_OTHERS_ERROR;
    }
    client_index = CA_TYPE_TER(req->ca) ? 1 : 0;
    (nd_mbase_connect_timeout(m))[channel][client_index] = 0;
    (nd_mbase_esam_connect_timeout(m))[channel][client_index] = 0;
    p_res = p_res + 2;
    *p_res++ = TYPE_date_time_s;
    rtc_get_from_tm(instance, temp);
    mem_swap_cpy(p_res, temp, 7);
    rsp->length = (uint16_t)(rsp->length + 10u);
    return (int)(p_req - req_buf);
}

static int esam_write_request(void *instance, uint8_t **pp, uint16_t buf_size,
                              uint8_t *buf, uint8_t *buffer, uint8_t *keybuf,
                              uint32_t *addr, uint16_t *txlen)
{
    uint8_t *p = *pp;
    uint8_t len1, len2;
    uint16_t decoded = 0;

    p += 3;
    p += axdr_decode(TYPE_octet_string, p,
                     (uint16_t)(buf_size - (uint16_t)(p - buf)), &decoded);
    len1 = (uint8_t)decoded;
    memcpy(buffer, p, len1);
    p += len1;
    p++;
    *addr = buf_to_uint32_msb(p);
    p += 4;
    len2 = *p++;
    *txlen = buf_to_uint16_msb(p);
    p += 2;
    memcpy(keybuf, p, (size_t)(len2 - 2));
    p += len2 - 2;
    p++;
    memcpy(keybuf + len2 - 2, buffer, len1);
    memcpy(keybuf + len2 - 2 + len1, p, 4);
    p += 4;
    *pp = p;
    return write_esam(instance, *addr, keybuf, *txlen);
}

static __attribute__((noinline)) uint8_t *put_tlv(uint8_t *out, uint8_t type, const void *src,
                        uint16_t len)
{
    out[0] = type;
    if (len <= 127u) {
        out[1] = (uint8_t)len;
        out += 2;
    } else if (len <= 0xffu) {
        out[1] = 0x81;
        out[2] = (uint8_t)len;
        out += 3;
    } else {
        out[1] = 0x82;
        out[2] = (uint8_t)(len >> 8);
        out[3] = (uint8_t)len;
        out += 4;
    }
    memcpy(out, src, len);
    return out + len;
}

static int oad4_mismatch(uint8_t **pp, uint32_t oad)
{
    uint8_t *p = *pp + 3;
    uint32_t value;

    value = buf_to_uint32_msb(p);
    *pp = p + 5;
    return value != oad;
}

static int ir_channel_ok(uint8_t channel, uint8_t client_index)
{
    if (client_index == 0 && channel != FR_698_CHL_IR) {
        return 0;
    }
    if (client_index == 1 && channel == FR_698_CHL_IR) {
        return 0;
    }
    return 1;
}

int nd_obj_action_other(void *ctx, const nd_obj_row_t *row,
                        const nd_dl698_object_req_t *req,
                        nd_dl698_object_rsp_t *rsp)
{
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    uint8_t *buf = (uint8_t *)req->data;
    uint16_t buf_size = req->data_len;
    uint8_t *apdu_rx = buf;
    uint8_t esam_inf[45] = { 0 };
    uint8_t method, buffer[162], keybuf[162], len = 0;
    uint16_t oad, pageid = 0, txlen = 0;
    int rxlen = 0, ret = 0;
    int16_t complen;
    uint8_t *p = buf;
    uint32_t temp = 0, s_index = 0, addr = 0, displayid = 0;
    uint32_t displayoad1 = 0, displayoad2 = 0;
    uint8_t *ptr_tmp = nd_sg_profile_scratch(ctx);
    uint8_t tmp_len = 0;
    uint8_t *out = rsp->data;
    uint8_t channel = 0;
    uint8_t client_index = 0;

    (void)row;
    if (req->channel < FR_698_CHL_NUM) {
        channel = req->channel;
    }
    oad = (uint16_t)(req->oad >> 16);
    method = (uint8_t)((req->oad >> 8) & 0xFFu);
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    if (CA_TYPE_TER(req->ca)) {
        client_index = 1;
    }
    switch (oad) {
    case 0xF001:
        if (method != 0x0a) {
            return -DAR_OTHERS_ERROR;
        }
        complen = (int16_t)action_file(ctx, p, ptr_tmp);
        if (complen > 0) {
            out += 2;
            *out++ = TYPE_structure;
            *out++ = 1;
            out = put_tlv(out, TYPE_octet_string, ptr_tmp,
                          (uint16_t)complen);
            rsp->length = (uint16_t)(out - rsp->data);
            return 22;
        }
        return -DAR_OTHERS_ERROR;
    case 0xF100:
        if (method == 0x03) {
            p++;
            addr = buf_to_uint32_lsb(p);
            p += 4;
            p += axdr_decode(TYPE_octet_string, p,
                             (uint16_t)(buf_size - (uint16_t)(p - buf)), &txlen);
            memcpy(keybuf, p, txlen);
            p += txlen;
            txlen = (uint16_t)(((uint16_t)keybuf[0] << 8) + keybuf[1]);
            rxlen = read_esam_data(ctx, addr, &keybuf[2], txlen);
            if (rxlen < 0) {
                return -DAR_OTHERS_ERROR;
            }
            out += 2;
            if (rxlen > 0xff) {
                *out++ = TYPE_octet_string;
                memcpy(out, &keybuf[2], (size_t)rxlen);
                out += rxlen;
            } else {
                out = put_tlv(out, TYPE_octet_string, &keybuf[2],
                              (uint16_t)rxlen);
            }
            rsp->length = (uint16_t)(out - rsp->data);
            return (int)(p - buf);
        } else if (method == 0x04) {
            ret = esam_write_request(ctx, &p, buf_size, buf, buffer, keybuf,
                                     &addr, &txlen);
            displayoad2 = buf_to_uint32_msb(buffer);
            if (ret < 0) {
                return -DAR_OTHERS_ERROR;
            }
            tmp_len = buffer[4];
            switch (displayoad2) {
            case 0x40020200:
                if (tmp_len < 5 || tmp_len > 32) {
                    return -DAR_TYPE_NOT_MATCH;
                }
                if (BCD_Check(&buffer[5], tmp_len) == 1) {
                    return -DAR_TYPE_NOT_MATCH;
                }
                if (nd_mbase_key_state(m) == 0) {
                    return -DAR_OTHERS_ERROR;
                }
                if (tmp_len < 6) {
                    tmp_len = 6;
                }
                memcpy(nd_mbase_meterNo(m), &buffer[5 + tmp_len - 6], 6);
                addr = static_addr(nd_mb_offset_meter_no());
                (void)nd_set_offset_port(port, addr,
                                         nd_mbase_meterNo(m), 6);
                break;
            case 0x40030200:
                if (tmp_len != 6) {
                    return -DAR_TYPE_NOT_MATCH;
                }
                s_index = param_addr(User_Number);
                (void)nd_set_index_port(port, s_index, &buffer[5], 6);
                break;
            case 0x401C0200:
            case 0x401D0200:
                if (tmp_len != 3) {
                    return -DAR_TYPE_NOT_MATCH;
                }
                break;
            default:
                return -DAR_OTHERS_ERROR;
            }
            return (int)(p - buf);
        } else if (method == 0x05) {
            return connect_failure(ctx, buf, rsp);
        } else if (method == 0x07) {
            keybuf[0] = TYPE_octet_string;
            keybuf[1] = 16;
            (void)read_esam_info(ctx, esam_inf, sizeof(esam_inf), 0x04);
            memcpy(&keybuf[2], &esam_inf[0], 16);
            addr = param_addr(BeforSet_KeyVer);
            (void)nd_set_index_port(port, addr, &keybuf[0], 18);
            uint8_t *pdata = apdu_rx + 3;
            uint16_t remain = (buf_size > 3u)
                                  ? (uint16_t)(buf_size - 3u) : 0u;
            rxlen = esam_key_updata(ctx, pdata, remain);
            if (rxlen > 0) {
                p = p + rxlen + 3;
                nd_mbase_key_state(m) = get_key_status(ctx);
                send_event_mesg_pro(ctx, NULL, SecretKeyWrS, NULL, 1);
            }
            return (int)(p - buf);
        } else if (method == 0x09) {
            ret = esam_write_request(ctx, &p, buf_size, buf, buffer, keybuf,
                                     &addr, &txlen);
            if (ret < 0) {
                return -DAR_OTHERS_ERROR;
            }
            if ((addr & 0x00000700u) == 0x00000700u) {
                if (0 < read_esam_info(ctx, keybuf, sizeof(keybuf), 0x08)) {
                    nd_mbase_AuthOn(m) = keybuf[0];
                } else {
                    nd_mbase_AuthOn(m) = 0;
                }
            }
            return (int)(p - buf);
        } else if (method == 0x0B) {
            if (!ir_channel_ok(channel, client_index)) {
                return -DAR_OTHERS_ERROR;
            }
            (void)read_esam_no(ctx, buffer, sizeof(buffer));
            memcpy(keybuf, &buffer[5], 8);
            addr = 0x80360002;
            txlen = 0;
            (void)write_esam(ctx, addr, buffer, txlen);
            memcpy(&keybuf[16], buffer, 8);
            p = p + 2;
            memcpy(&keybuf[8], p, 8);
            p = p + 8;
            if (client_index == 0) {
                memcpy(buffer, keybuf, 16);
                addr = 0x80080803;
                txlen = 0x0010;
                rxlen = write_esam(ctx, addr, buffer, txlen);
            } else {
                memcpy(buffer, &keybuf[8], 8);
                addr = 0x80080004;
                txlen = 0x0008;
                rxlen = write_esam(ctx, addr, buffer, txlen);
            }
            if (rxlen < 0) {
                return -DAR_OTHERS_ERROR;
            }
            addr = 0x80040008;
            txlen = 0;
            (void)write_esam(ctx, addr, &keybuf[24], txlen);
            *out++ = 0;
            *out++ = 1;
            *out++ = TYPE_structure;
            *out++ = 4;
            out = put_tlv(out, TYPE_octet_string, &keybuf[2], 6);
            out = put_tlv(out, TYPE_octet_string, &keybuf[16], 8);
            out = put_tlv(out, TYPE_octet_string, &buffer[0], 8);
            out = put_tlv(out, TYPE_RN, &keybuf[24], 8);
            nd_mbase_esam_power_close_dly(m) = 60;
            rsp->length = (uint16_t)(out - rsp->data);
            return (int)(p - buf);
        } else if (method == 0x0C) {
            if (!ir_channel_ok(channel, client_index)) {
                return -DAR_OTHERS_ERROR;
            }
            p = p + 2;
            memcpy(buffer, p, 8);
            p = p + 8;
            addr = 0x80060001;
            txlen = 8;
            rxlen = write_esam(ctx, addr, buffer, txlen);
            if (rxlen < 0) {
                return -DAR_OTHERS_ERROR;
            }
            addr = param_addr(IrAuthenTime);
            (void)nd_get_index_port(port, addr, buffer, 4);
            temp = buf_to_uint32_msb(buffer);
            if (client_index) {
                nd_mbase_term_auth_timeout(m) = temp * 60;
            } else {
                nd_mbase_infrared_auth_timeout(m) = temp * 60;
            }
            if (client_index) {
                (void)stategrid_dl698_disconnect_all_channel(ctx, client_index);
            } else {
                (void)stategrid_dl698_disconnect(ctx, client_index, channel);
            }
            return (int)(p - buf);
        }
        break;
    case 0xF101:
        if (method == 1) {
            if (*p != TYPE_integer) {
                return -DAR_OTHERS_ERROR;
            }
            memset(ptr_tmp, 0, SecurityMode_EXData_LEN);
            s_index = param_addr(SecurityMode_EXData);
            (void)nd_set_index_port(port, s_index, ptr_tmp,
                                    SecurityMode_EXData_LEN);
            p += 2;
            return (int)(p - buf);
        } else if (method == 127) {
            return f101_m127(ctx, buf);
        } else if (method == 128) {
            return f101_m128(ctx, buf);
        } else if (method == 129) {
            return f101_m129(ctx, buf);
        }
        return -DAR_RW_REJECT;
    case 0xF201:
    case 0xF205:
    case 0xF207: {
        uint32_t want;
        if (method != 127) {
            return -DAR_RW_REJECT;
        }
        want = (oad == 0xF201) ? 0xF2010201u
             : (oad == 0xF205) ? 0xF2050201u : 0xF2070201u;
        if (oad4_mismatch(&p, want)) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        if (oad == 0xF201) {
            if (*p > 10 || *(p + 1) != 2 || *(p + 2) != 8 || *(p + 3) != 1
                || *(p + 4) != 0) {
                return -DAR_BUFFER_OVERFLOW;
            }
            nd_mbase_baud_chg(m) = 0;
            if (nd_mbase_Baut_rs485(m) != *p) {
                nd_mbase_Baut_rs485(m) = *p;
                nd_mbase_baud_chg(m) = 0x01;
                set_static_bytes(port, nd_mb_offset_baut_rs485(),
                                 (uint8_t *)&m->Baut_rs485, 1);
            }
            p += 7;
        } else if (oad == 0xF205) {
            if (*p != 0 && *p != 1) {
                return -DAR_BUFFER_OVERFLOW;
            }
            nd_mbase_relay_ctl_mode(m) = *p++;
        } else {
            if (*p != F_PortSec && *p != F_PortTouCut) {
                return -DAR_OTHERS_ERROR;
            }
            nd_mbase_MulPortMode(m) = *p++;
            opreate_second_pluse(
                (F_PortTouCut == nd_mbase_MulPortMode(m)) ? 3 : 1);
        }
        return (int)(p - buf);
    }
    case 0xF202:
        if (method == 127) {
            p = p + 13;
            return -DAR_COMM_SPEED_CANNOT_CHANGE;
        }
        return -DAR_RW_REJECT;
    case 0xF209:
        if (method == 128) {
            p = p + 3;
            temp = buf_to_uint32_msb(p);
            p = p + 4;
            if (*(p + 1) > 10) {
                return -DAR_COMM_SPEED_CANNOT_CHANGE;
            }
            p++;
            if (temp != 0xF2090201u && temp != 0xF20902FDu) {
                return -DAR_OBJECT_NOT_EXIST;
            }
            if (*p > 10 || *(p + 1) != 2 || *(p + 2) != 8 || *(p + 3) != 1
                || *(p + 4) != 0) {
                return -DAR_COMM_SPEED_CANNOT_CHANGE;
            }
            nd_mbase_baud_chg(m) = 0;
            if (temp == 0xF20902FDu) {
                if (channel != FR_698_CHL_PLC) {
                    return -DAR_RW_REJECT;
                }
                if (nd_mbase_Baut_plc_neg(m) != *p) {
                    nd_mbase_Baut_plc_neg(m) = *p;
                    nd_mbase_baud_chg(m) = 0x04;
                }
            } else {
                if (nd_mbase_Baut_plc(m) != *p) {
                    nd_mbase_Baut_plc(m) = *p;
                    nd_mbase_baud_chg(m) = 0x02;
                    set_static_bytes(port, nd_mb_offset_baut_plc(),
                                     (uint8_t *)&m->Baut_plc, 1);
                }
            }
            p = p + 5;
        } else {
            return -DAR_RW_REJECT;
        }
        return (int)(p - buf);
    case 0xF300:
    case 0xF301:
        switch (method) {
        case 0x03:
        case 0x04: {
            uint8_t n;
            uint8_t key;

            if (oad == 0xF300 || p[0] != 0) {
                return (oad == 0xF300) ? -DAR_RW_REJECT
                                       : -DAR_TYPE_NOT_MATCH;
            }
            n = nd_mbase_lcd_keydis_list_num(m);
            key = nd_mbase_KeyPtr(m);
            if (n > 0) {
                if (method == 0x03) {
                    key = (key >= (uint8_t)(n - 1)) ? 0 : (uint8_t)(key + 1);
                } else {
                    key = (key == 0) ? (uint8_t)(n - 1) : (uint8_t)(key - 1);
                }
            } else {
                key = 0;
            }
            nd_mbase_KeyPtr(m) = key;
            s_index = param_addr((uint16_t)(KeyDisplayList + key));
            (void)nd_get_index_port(port, s_index, (uint8_t *)&pageid, 2);
            if (pageid == 0xFFFF) {
                pageid = 0xFFFE;
            }
            nd_mbase_Page_ID(m) = pageid;
            nd_mbase_AutoInv(m) =
                (uint32_t)(nd_mbase_lcd_keydis_keep_sec(m) + 1);
            nd_mbase_BackLightTmr(m) = 60;
            return 1;
        }
        case 0x05:
            p += 2;
            if (*p != TYPE_CSD || (p[1] != 0 && p[1] != 1)) {
                return -1;
            }
            len = p[1] ? 8 : 4;
            p += 2;
            displayoad1 = buf_to_uint32_msb(p);
            if (len == 8) {
                p += 5;
                displayoad2 = buf_to_uint32_msb(p);
            }
            p += 5;
            displayid = display_oad_to_id((unsigned char *)&displayoad1,
                                          (unsigned char *)&displayoad2,
                                          *p, len);
            p += 2;
            if (displayid == 0) {
                return -DAR_BUFFER_OVERFLOW;
            }
            nd_mbase_Page_ID(m) = displayid;
            nd_mbase_AutoInv(m) = buf_to_uint16_msb(p);
            p += 2;
            nd_mbase_AutoInv(m) += 1;
            nd_mbase_BackLightTmr(m) =
                (uint32_t)(nd_mbase_lcd_checkdis_keep_sec(m) + 1);
            return (int)(p - buf);
        case 0x06:
            nd_mbase_AutoPtr(m) = 0xFF;
            nd_mbase_Page_ID(m) = 0xFFFF;
            p++;
            nd_mbase_AutoInv(m) = buf_to_uint16_msb(p);
            p += 2;
            nd_mbase_AutoInv(m) += 1;
            if ((nd_mbase_AutoInv(m) > 30) || (nd_mbase_AutoInv(m) == 0)) {
                nd_mbase_BackLightTmr(m) = 5;
            } else {
                nd_mbase_BackLightTmr(m) = nd_mbase_AutoInv(m);
            }
            return (int)(p - buf);
        default:
            return -DAR_RW_REJECT;
        }
    default:
        return -DAR_RW_REJECT;
    }
    return -DAR_RW_REJECT;
}
