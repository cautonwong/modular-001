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

/* Legacy nd_size() accepted any OAD the GET map could answer. Probe the
 * generated GET dispatcher with the scheme bits masked, as the legacy map
 * lookup did. */
int nd_sg698_oad_supported(void *ctx, uint32_t oad)
{
    nd_dl698_object_req_t req;
    nd_dl698_object_rsp_t rsp;
    uint32_t key = oad & 0xFFFF1FFFu;

    memset(&req, 0, sizeof(req));
    req.oad = key;
    req.oid = (uint16_t)(key >> 16);
    req.access = ND_DL698_ACCESS_GET;
    req.ca = 0xFF;
    req.no_context = 1;
    memset(&rsp, 0, sizeof(rsp));
    rsp.req = &req;
    rsp.data = nd_sg_profile_scratch(ctx);
    rsp.capacity = 2048;
    return nd_sg698_dispatch(ctx, &req, &rsp) >= 0;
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
    if (mode == 0) {
        if (value > 3) {
            return -DAR_OTHERS_ERROR;
        }
        id = addr.report_flag;
    } else {
        if (value > 1) {
            return -DAR_OTHERS_ERROR;
        }
        id = addr.report_mode;
    }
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

    if ((uint8_t)oad != 0 || *p++ != TYPE_enum) {
        return -DAR_OTHERS_ERROR;
    }
    value = *p++;
    ret = set_event_report_flag_mode(instance, oad, value, mode);
    if (ret <= 0) {
        return ret;
    }
    if (mode == 0) {
        report_3320flag_set_from_698(instance, oad, value);
    }
    stategrid_event_out_check(instance);
    return (int)(p - buf);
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
        if (ptr[0] > 60) {
            return false;
        }
        break;
    case 0x5003:
        if (ptr[0] > 24) {
            return false;
        }
        break;
    case 0x5004:
        if (ptr[0] > 28) {
            return false;
        }
        break;
    case 0x5006:
        if (ptr[0] > 12) {
            return DAR_OTHERS_ERROR;
        }
        break;
    default:
        return false;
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
    uint8_t *p = buf;
    uint8_t i, count, index = (uint8_t)oad;
    uint32_t s_index;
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
    if (index == 0) {
        if (p[0] != TYPE_structure || p[1] != count) {
            return -DAR_OTHERS_ERROR;
        }
        p += 2;
        for (i = 0; i < count; i++) {
            if (*p != para_pack.event_para[i].tag) {
                return -DAR_OTHERS_ERROR;
            }
            p++;
            mem_swap_cpy(para_pack.event_para[i].ctrlblock_para, p,
                         para_pack.event_para[i].datalen);
            p += para_pack.event_para[i].datalen;
        }
    } else {
        i = (uint8_t)(index - 1);
        if (*p != para_pack.event_para[i].tag) {
            return -DAR_OTHERS_ERROR;
        }
        p++;
        mem_swap_cpy(para_pack.event_para[i].ctrlblock_para, p,
                     para_pack.event_para[i].datalen);
        p += para_pack.event_para[i].datalen;
    }
    s_index = get_res(DEV_EEPROM, mbase_block_static_eprom)
              + nd_mb_offset_over_current_threshold();
    s_len = (uint16_t)(nd_mb_offset_zero_line_errs_duration_para()
                       - nd_mb_offset_over_current_threshold()
                       + sizeof(nd_mbase_ZeroLineErrS_duration_para(nd_mb_mbase(ctx))));
    (void)nd_set_offset_port(
        stategrid_resource_port((stategrid_context_t *)ctx), s_index,
        (uint8_t *)&nd_mbase_OverCurrent_threshold(nd_mb_mbase(ctx)), s_len);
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
    if ((oi >= 0x3000u && oi <= 0x3008u) || oi == 0x300Bu) {
        if (attr == 2) {
            return event_set_obj(ctx, req->oad, buf);
        }
        if (attr == 5) {
            return event_set_para(ctx, req->oad, buf);
        }
        if (attr == 11) {
            return fr_set_event_report_flag_mode(ctx, req->oad, buf, 0);
        }
        if (attr == 15) {
            return fr_set_event_report_flag_mode(ctx, req->oad, buf, 1);
        }
    } else {
        if (attr == 3) {
            return event_set_obj(ctx, req->oad, buf);
        }
        if (attr == 6) {
            return event_set_para(ctx, req->oad, buf);
        }
        if (attr == 8) {
            return fr_set_event_report_flag_mode(ctx, req->oad, buf, 0);
        }
        if (attr == 11) {
            return fr_set_event_report_flag_mode(ctx, req->oad, buf, 1);
        }
    }
    return -DAR_RW_REJECT;
}

static int event_edit_capture(void *ctx, uint32_t id, uint8_t *buf, int add)
{
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    uint8_t tempbuf[200];
    uint8_t *p = buf;
    uint8_t i, num, maxnum;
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
        if (nd_get_index_port(port, addr.capture, tempbuf,
                              sizeof(tempbuf)) < 0) {
            tempbuf[0] = 0;
        }
    } else {
        int ret = oad_class_ok(capture_oad);

        if (ret < 0) {
            return ret;
        }
        if (nd_get_index_port(port, addr.capture, tempbuf,
                              sizeof(tempbuf)) < 0) {
            return -DAR_OTHERS_ERROR;
        }
    }
    num = tempbuf[0];
    if (add) {
        if (num >= maxnum) {
            return -DAR_BUFFER_OVERFLOW;
        }
        for (i = 0; i < num; i++) {
            if (capture_oad == buf_to_uint32_msb(tempbuf + 1 + i * 4)) {
                return -DAR_RW_REJECT;
            }
        }
        memcpy(tempbuf + 1 + num * 4, p + 1, 4);
        tempbuf[0] = (uint8_t)(num + 1);
        if (event_record_size_sectors(ctx, tempbuf, id) <= 0) {
            return -DAR_BUFFER_OVERFLOW;
        }
    } else {
        if (num > maxnum || num == 0) {
            return -DAR_OTHERS_ERROR;
        }
        for (i = 0; i < num; i++) {
            if (capture_oad == buf_to_uint32_msb(tempbuf + 1 + i * 4)) {
                break;
            }
        }
        if (i >= num) {
            return -DAR_OTHERS_ERROR;
        }
        {
            size_t move_len = (size_t)record->capture_len
                              - (size_t)(1 + i * 4);
            if (move_len > 4u) {
                memmove(tempbuf + 1 + i * 4, tempbuf + 5 + i * 4,
                        move_len - 4u);
            }
            memset(tempbuf + record->capture_len - 4, 0, 4);
        }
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
        if (nd_mbase_factor_mode(nd_mb_mbase(ctx)) == false
            && (req->time_tag_valid != 1 || req->time_tag[0] == 0)) {
            return -DAR_TIME_TAG_INVALID;
        }
        if (oi == 0x3013u || oi == 0x3014u || oi == 0x3015u) {
            return -DAR_RW_REJECT;
        }
        (void)event_clear_omd_add(ctx, req->oad, 0);
        if (clr_record(ctx, req->oad) < 0) {
            return -DAR_OBJECT_NOT_EXIST;
        }
        (void)stategrid_report_3320_list_confirmed_all_channel(ctx, req->oad);
        nd_mbase_flag_event_clear(nd_mb_mbase(ctx)) = 0;
        record_event_no_mesg_pro(ctx, NULL, EventClrS, NULL, 1);
        return (int)(p - (uint8_t *)req->data);
    case 4:
        return event_edit_capture(ctx, req->oad, p, 1);
    case 5:
        return event_edit_capture(ctx, req->oad, p, 0);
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

static int general_set_4_para(void *instance, uint32_t id, uint8_t *buf,
                              uint16_t buf_size)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint16_t oad = (uint16_t)(id >> 16);
    uint8_t attribute = (uint8_t)((id & 0x00001F00u) >> 8);
    uint8_t *p = buf;
    uint8_t *ptr_tmp = nd_sg_profile_scratch(instance);
    uint8_t timer[6];
    uint16_t tag_datalen, datalen;

    for (uint16_t i = 0; i < sizeof(general_set4_table)
                               / sizeof(general_set4_table[0]); i++) {
        const general_set4_t *entry = &general_set4_table[i];
        if (oad != entry->oad) {
            continue;
        }
        if (attribute != 0x02) {
            return -DAR_RW_REJECT;
        }
        if (entry->flags & SET4_REJECT) {
            return -DAR_RW_REJECT;
        }
        if ((entry->flags & (SET4_FACTORY | SET4_FACTORY_ASCII))
            && nd_mbase_factor_mode(nd_mb_mbase(instance)) == false) {
            return -DAR_RW_REJECT;
        }
        if ((entry->flags & (SET4_FACTORY_ASCII | SET4_ASSET)) && *p != 0x0A) {
            return (entry->flags & SET4_ASSET) ? -DAR_TYPE_NOT_MATCH
                                               : -DAR_RW_REJECT;
        }
        if (entry->flags & SET4_WEEKEND) {
            if (*p != 4) {
                return -DAR_TYPE_NOT_MATCH;
            }
            nd_mbase_Fee(nd_mb_mbase(instance)) |=
                F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
        } else if (entry->flags & SET4_WEEKDAY) {
            if (*p != 17) {
                return -DAR_TYPE_NOT_MATCH;
            }
            if (p[1] == 0 || p[1] > ND_TARIFF_MAX_DAY_TABLES) {
                return -DAR_OTHERS_ERROR;
            }
            nd_sg698_read_oad(instance, id, timer, 2);
            (void)nd_set_index_port(port, param_addr(BeforSet_WeekTab), timer, 2);
            record_event_no_mesg_pro(instance, NULL, WeekTabWrS, NULL, 1);
            nd_mbase_Fee(nd_mb_mbase(instance)) |=
                F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
        } else if (entry->flags & SET4_CHANGE_TIME) {
            if (!(p[7] == 0xFF && p[6] == 0 && p[5] == 0 && p[4] == 0
                  && p[3] == 0 && p[2] == 0 && p[1] == 0)) {
                uint16_t year2;
                mem_swap_cpy(&year2, p + 1, 2);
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
            nd_mbase_Fee(nd_mb_mbase(instance)) |= F_ChangeTmOn;
        } else if (entry->flags & SET4_PASSWORD) {
            nd_mbase_password_err_cnt(nd_mb_mbase(instance)) = 0;
        }
        tag_datalen = axdr_get_len(p, buf_size);
        memset(ptr_tmp, 0, entry->offset + entry->len);
        if (entry->offset > tag_datalen) {
            return -DAR_OTHERS_ERROR;
        }
        datalen = (uint16_t)(tag_datalen - entry->offset);
        if (datalen > entry->len) {
            return -DAR_BUFFER_OVERFLOW;
        }
        ndv_memcopy(ptr_tmp, p + entry->offset, datalen);
        (void)nd_set_index_port(port, param_addr(entry->s_index), ptr_tmp,
                                entry->len);
        return tag_datalen;
    }
    return 0;
}

static int set_support_protocol_list(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t *tmp = nd_sg_profile_scratch(instance);
    uint8_t *tmp_cache = tmp;
    uint8_t index = (uint8_t)(id & 0xFFu);
    uint8_t i, count, len, maxlen;
    uint32_t addr;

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
            if (p[0] != TYPE_visible_string || len > maxlen - 1) {
                return -DAR_OTHERS_ERROR;
            }
            ndv_memcopy(tmp, &p[1], (uint16_t)(len + 1));
            p += len + 2;
            tmp += maxlen;
        }
        addr = param_addr(Protocol_List);
        (void)nd_set_index_port(port, addr, tmp_cache,
                                (uint16_t)(tmp - tmp_cache));
        p = p + (uint16_t)(tmp - tmp_cache);
    } else {
        len = p[1];
        if (p[0] != TYPE_visible_string || len > maxlen - 1) {
            return -DAR_OTHERS_ERROR;
        }
        addr = param_addr(Protocol_List);
        (void)nd_get_index_port(port, addr, tmp_cache, 76);
        ndv_memcopy(tmp_cache + (index - 1) * maxlen + 1, &p[1], len + 1);
        (void)nd_set_index_port(port, addr, tmp_cache, 76);
        p += len + 2;
    }
    return (int)(p - buf);
}

static int set4300(void *instance, uint32_t id, uint8_t *buf, uint16_t buf_size)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t *ptr_tmp = nd_sg_profile_scratch(instance);
    uint8_t j, i, timer[6], num, tmpbuf[60] = { 0 };
    uint16_t idl = (uint16_t)(id & 0xFFFFu);
    uint16_t year2;
    uint16_t tag_datalen, datalen;
    uint32_t addr, chn;

    if (!nd_mb_valid(instance)) {
        return -DAR_OTHERS_ERROR;
    }
    for (i = 0; i < sizeof(set4300_table) / sizeof(set4300_table[0]); i++) {
        if (idl != set4300_table[i].oad) {
            continue;
        }
        switch (idl) {
        case 0x0200:
            if (nd_mbase_factor_mode(nd_mb_mbase(instance)) == false) {
                return -DAR_RW_REJECT;
            }
            if (p[1] > 32) {
                return -DAR_TYPE_NOT_MATCH;
            }
            break;
        case 0x0400:
            if (nd_mbase_factor_mode(nd_mb_mbase(instance)) == false) {
                return -DAR_RW_REJECT;
            }
            mem_swap_cpy(&year2, p + 1, 2);
            if (year2 < 2000) {
                return -DAR_RW_REJECT;
            }
            year2 = (uint16_t)(year2 - 2000);
            timer[0] = p[4];
            timer[1] = p[3];
            timer[2] = (uint8_t)year2;
            timer[3] = p[5];
            timer[4] = p[6];
            timer[5] = p[7];
            if (Date_Format_Check(timer) || Time_Format_Check(&timer[3])) {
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
        tag_datalen = axdr_get_len(p, buf_size);
        memset(ptr_tmp, 0, set4300_table[i].offset + set4300_table[i].len);
        if (set4300_table[i].offset > tag_datalen) {
            return -DAR_OTHERS_ERROR;
        }
        datalen = (uint16_t)(tag_datalen - set4300_table[i].offset);
        if (datalen > set4300_table[i].len) {
            return -DAR_BUFFER_OVERFLOW;
        }
        ndv_memcopy(ptr_tmp, p + set4300_table[i].offset, datalen);
        addr = param_addr(set4300_table[i].s_index);
        (void)nd_set_index_port(port, addr, ptr_tmp, set4300_table[i].len);
        stategrid_event_out_check(instance);
        return tag_datalen;
    }

    switch (idl) {
    case 0x0300:
        if (nd_mbase_factor_mode(nd_mb_mbase(instance)) == false) {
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
            (void)nd_set_index_port(port, param_addr(entry->s_index), p,
                                    entry->len);
            p += entry->len;
        }
        return (int)(p - buf);
    case 0x0600:
    case 0x0601:
    case 0x0602:
    case 0x0603:
        if (nd_mbase_factor_mode(nd_mb_mbase(instance)) == false) {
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
            if (chn == 0xf2020201u
                || (chn != 0xf2010201u && chn != 0xf2090201u)) {
                return -DAR_OTHERS_ERROR;
            }
            uint32_to_buf_lsb(chn, &tmpbuf[4 * i + 1]);
        }
        addr = param_addr(Report_channel);
        (void)nd_set_index_port(port, addr, tmpbuf, 13);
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
    switch (index) {
    case 0:
        if (p[1] > ND_TARIFF_MAX_SEASONS) {
            return DAR_TIME_ZONE_EXCEED;
        }
        break;
    case 2:
        if (p[1] > ND_TARIFF_MAX_PERIODS) {
            return DAR_DAY_INTERVAL_EXCEED;
        }
        break;
    case 1:
        if (p[1] > ND_TARIFF_MAX_DAY_TABLES) {
            return DAR_OTHERS_ERROR;
        }
        break;
    case 3:
        if (p[1] > ND_TARIFF_MAX_FEES) {
            return DAR_TARIFF_NUM_EXCEED;
        }
        break;
    case 4:
        if (p[1] > ND_TARIFF_MAX_HOLIDAYS) {
            return DAR_BUFFER_OVERFLOW;
        }
        break;
    default:
        break;
    }
    return 0;
}

int after_Time_set_hook(void *instance)
{
    record_rollback_after_set_time(instance, 0);
    nd_mbase_Fee(nd_mb_mbase(instance)) |=
        F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
    nd_mbase_RTCErrS_status(nd_mb_mbase(instance)) = 0;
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
    uint8_t settime[8] = { 0 };
    uint16_t oad;

    rtc_get_from_tm(instance, raw);
    mem_swap_cpy(saved, raw, 7);
    (void)nd_set_index_port(port, param_addr(BeforSetT_Time), saved, 7);
    mem_swap_cpy((uint8_t *)&oad, p, 2);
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

        mem_swap_cpy((uint8_t *)&old_year, saved, 2);
        if (saved[3] != (uint8_t)now->tm_mday
            || saved[2] != (uint8_t)(now->tm_mon + 1)
            || old_year != (uint16_t)(now->tm_year + 1900)) {
            nd_mbase_boardadjtime(nd_mb_mbase(instance)) = 0;
        }
    }
    rtc_get_from_tm(instance, raw);
    mem_swap_cpy(saved, raw, 7);
    (void)nd_set_index_port(port, param_addr(AfterSetT_Time), saved, 7);
    record_event_no_mesg_pro(instance, NULL, event_id, NULL, 1);
    (void)after_Time_set_hook(instance);
    return 8;
}

static int set_4000_time(void *instance, uint32_t id, uint8_t *buf)
{
    uint8_t *p = buf;
    uint8_t timer[6];
    uint16_t year2;

    (void)id;
    if (p[0] != TYPE_date_time_s) {
        return -DAR_TYPE_NOT_MATCH;
    }
    p++;
    mem_swap_cpy(&year2, p, 2);
    if (year2 >= 2100 || year2 < 2000) {
        return -DAR_OTHERS_ERROR;
    }
    year2 = (uint16_t)(year2 - 2000);
    timer[0] = p[3];
    timer[1] = p[2];
    timer[2] = (uint8_t)year2;
    timer[3] = p[4];
    timer[4] = p[5];
    timer[5] = p[6];
    if (Date_Format_Check(timer) || Time_Format_Check(&timer[3])) {
        return -DAR_OTHERS_ERROR;
    }
    return rtc_finish_set(instance, p, timer, SetTimeS, 1);
}

static int set_4000_limit(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t index = (uint8_t)(id & 0xFFu);
    uint32_t s_index;

    if (index > 2) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (index == 0) {
        p += 2;
    }
    if (index == 0 || index == 1) {
        p++;
        mem_swap_cpy((uint8_t *)&nd_mbase_Limit_T_Min(nd_mb_mbase(instance)),
                     p, 2);
        s_index = static_addr(nd_mb_offset_limit_t_min());
        (void)nd_set_offset_port(
            port, s_index,
            (uint8_t *)&nd_mbase_Limit_T_Min(nd_mb_mbase(instance)), 2);
        p += 2;
    }
    if (index == 0 || index == 2) {
        p++;
        mem_swap_cpy((uint8_t *)&nd_mbase_Limit_T_Max(nd_mb_mbase(instance)),
                     p, 2);
        s_index = static_addr(nd_mb_offset_limit_t_max());
        (void)nd_set_offset_port(
            port, s_index,
            (uint8_t *)&nd_mbase_Limit_T_Max(nd_mb_mbase(instance)), 2);
        p += 2;
    }
    return (int)(p - buf);
}

static int set_4001_address(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint16_t oad = (uint16_t)(id >> 16);
    uint8_t buffer[42] = { 0 };
    uint32_t s_index;
    int len;

    if (get_OAD_Attribute(id) != 0x02) {
        return -DAR_RW_REJECT;
    }
    len = p[1];
    if (len <= 6) {
        memset(buffer, 0, 6);
        memcpy(&buffer[6 - p[1]], p + 2, (size_t)len);
    } else {
        return -DAR_BUFFER_OVERFLOW;
    }
    p += 2;
    if (BCD_Check(buffer, 6) == 1) {
        return -DAR_TYPE_NOT_MATCH;
    }
    if (oad == 0x4001) {
        mem_swap_cpy(nd_mbase_tsa(nd_mb_mbase(instance)), buffer, 6);
        s_index = static_addr(nd_mb_offset_tsa());
        (void)nd_set_offset_port(port, s_index,
                                 nd_mbase_tsa(nd_mb_mbase(instance)), 6);
    } else {
        s_index = param_addr(User_Number);
        (void)nd_set_index_port(port, s_index, buffer, 6);
    }
    p += len;
    return (int)(p - buf);
}

static int set_4004_location(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t index = (uint8_t)(id & 0xFFu);
    uint16_t s_index;
    uint8_t len = 0;
    uint32_t addr;

    if (get_OAD_Attribute(id) != 0x02) {
        return -DAR_RW_REJECT;
    }
    if (index == 0) {
        if (p[5] > 1 || p[15] > 1) {
            return -DAR_BUFFER_OVERFLOW;
        }
        p += 2;
        (void)nd_set_index_port(port, param_addr(Meter_Location1), p, 10);
        p += 10;
        (void)nd_set_index_port(port, param_addr(Meter_Location2), p, 10);
        p += 10;
        (void)nd_set_index_port(port, param_addr(Meter_Location3), p, 5);
        p += 5;
        return (int)(p - buf);
    } else if (index == 1) {
        s_index = Meter_Location1;
        len = 10;
    } else if (index == 2) {
        s_index = Meter_Location2;
        len = 10;
    } else if (index == 3) {
        s_index = Meter_Location3;
        len = 5;
    } else {
        return -DAR_RW_REJECT;
    }
    addr = param_addr(s_index);
    (void)nd_set_index_port(port, addr, p, len);
    p += len;
    return (int)(p - buf);
}

static int set_4007_lcd(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t index = (uint8_t)(id & 0xFFu);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t lens[] = { 1, 2, 2, 2, 1, 1, 1 };
    uint8_t offset[] = { 0, 1, 3, 5, 7, 8, 9 };
    uint8_t *fields[] = {
        (uint8_t *)&m->lcd_poweron_all_dis_time,
        (uint8_t *)&m->backlight_key_time,
        (uint8_t *)&m->lcd_checkdis_keep_sec,
        (uint8_t *)&m->lcd_nopower_key_keep_sec,
        &m->energy_point,
        &m->power_point,
        &m->lcd_12_mean,
    };
    uint32_t s_index;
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
            mem_swap_cpy(fields[i], p, lens[i]);
            p += lens[i];
        }
        s_index = static_addr(nd_mb_offset_lcd_poweron_all_dis_time());
        uint16_t s_len = (uint16_t)(nd_mb_offset_lcd_autodis_list_num()
                                    - nd_mb_offset_lcd_poweron_all_dis_time());
        (void)nd_set_offset_port(port, s_index, fields[0], s_len);
        return (int)(p - buf);
    } else if (index < 8) {
        switch (index) {
        case 0x01:
            if (p[1] < 5 || p[1] > 30) {
                return -DAR_OTHERS_ERROR;
            }
            break;
        case 0x05:
        case 0x06:
            if (p[1] > 4) {
                return -DAR_OTHERS_ERROR;
            }
            break;
        case 0x07:
            if (p[1] > 1) {
                return -DAR_OTHERS_ERROR;
            }
            break;
        default:
            break;
        }
        p++;
        mem_swap_cpy(fields[index - 1], p, lens[index - 1]);
        s_index = static_addr(nd_mb_offset_lcd_poweron_all_dis_time()
                              + offset[index - 1]);
        (void)nd_set_offset_port(port, s_index, fields[index - 1],
                                 lens[index - 1]);
        p += lens[index - 1];
        return (int)(p - buf);
    }
    return -DAR_OTHERS_ERROR;
}

static int set_4011_holiday(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t index = (uint8_t)(id & 0xFFu);
    uint8_t temp[114] = { 0 };
    uint8_t buffer[42] = { 0 };
    uint8_t timer[6];
    uint16_t year2;
    uint32_t s_index;

    if (index == 0 || index > ND_TARIFF_MAX_HOLIDAYS) {
        return -DAR_RW_REJECT;
    }
    if (!(p[3] == 0xFF && p[4] == 0xFF && p[5] == 0xFF && p[6] == 0xFF
          && p[7] == 0xFF && p[9] == 0xFF)) {
        if (p[9] == 0 || p[9] > ND_TARIFF_MAX_DAY_TABLES) {
            return -DAR_RW_REJECT;
        }
        mem_swap_cpy(&year2, p + 3, 2);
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
    nd_sg698_read_oad(instance, id, temp, 10);
    s_index = param_addr(BeforSet_Holiday);
    (void)nd_set_index_port(port, s_index, temp, 10);
    temp[0] = TYPE_OAD;
    uint32_to_buf_msb(id, &temp[1]);
    s_index = param_addr(Set_Holiday_Oad);
    (void)nd_set_index_port(port, s_index, temp, 5);
    p += 3;
    memcpy(buffer, p, 5);
    p += 6;
    buffer[5] = *p++;
    s_index = param_addr((uint16_t)(HoliDay_Table + (index - 1)));
    (void)nd_set_index_port(port, s_index, buffer, 6);
    record_event_no_mesg_pro(instance, NULL, HolidayWrS, NULL, 1);
    nd_mbase_Fee(nd_mb_mbase(instance)) |=
        F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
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

static int set_tariff_table(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint16_t oad = (uint16_t)(id >> 16);
    uint8_t index = (uint8_t)(id & 0xFFu);
    uint8_t temp[114] = { 0 };
    uint8_t buffer[42] = { 0 };
    uint8_t i, num, count = 0;
    uint16_t addr;
    nd_tariff_interval_t entries[ND_TARIFF_MAX_PERIODS];
    nd_tariff_error_t error;
    uint32_t s_index;

    if (oad == 0x4014u || oad == 0x4015u) {
        if (index > ND_TARIFF_MAX_SEASONS) {
            return -DAR_TIME_ZONE_EXCEED;
        }
        if (oad == 0x4014u
            && nd_mbase_factor_mode(nd_mb_mbase(instance)) == false) {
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
            for (i = 0; i < num; i++) {
                p += 3;
                buffer[i * 3] = *p++;
                p++;
                buffer[i * 3 + 1] = *p++;
                p++;
                buffer[i * 3 + 2] = *p++;
                entries[i].start = (uint16_t)(
                    ((uint16_t)buffer[i * 3] << 8) | buffer[i * 3 + 1]);
                entries[i].value = buffer[i * 3 + 2];
            }
            if (tariff_flow_ok(buffer, num, 0) < 0) {
                return -DAR_RW_REJECT;
            }
            s_index = param_addr((uint16_t)(SeasonDay_Para + 1));
            (void)nd_get_index_port(port, s_index, &count, 1);
            error = nd_tariff_validate_seasons(entries, num, count);
            if (error == ND_TARIFF_ERR_COUNT || error == ND_TARIFF_ERR_EMPTY) {
                return -DAR_TIME_ZONE_EXCEED;
            }
            if (error != ND_TARIFF_VALID) {
                return -DAR_RW_REJECT;
            }
            if (oad == 0x4015u) {
                nd_sg698_read_oad(instance, 0x40150200, temp, 114);
                s_index = param_addr(BeforSet_SeasonT);
                (void)nd_set_index_port(port, s_index, temp, 114);
            }
            for (i = num; i < ND_TARIFF_MAX_SEASONS; i++) {
                buffer[i * 3] = buffer[(num - 1) * 3];
                buffer[i * 3 + 1] = buffer[(num - 1) * 3 + 1];
                buffer[i * 3 + 2] = buffer[(num - 1) * 3 + 2];
            }
            s_index = param_addr(addr);
            (void)nd_set_index_port(port, s_index, buffer,
                                    3 * ND_TARIFF_MAX_SEASONS);
        } else {
            if (p[0] != TYPE_structure || p[1] != 3 || p[3] == 0
                || p[3] > 12 || p[5] == 0
                || p[5] > nd_calendar_days_in_month(p[3], 2001)
                || p[7] == 0 || p[7] > ND_TARIFF_MAX_DAY_TABLES) {
                return -DAR_RW_REJECT;
            }
            if (oad == 0x4015u) {
                nd_sg698_read_oad(instance, 0x40150200, temp, 114);
                s_index = param_addr(BeforSet_SeasonT);
                (void)nd_set_index_port(port, s_index, temp, 114);
            }
            p += 3;
            buffer[0] = *p++;
            p++;
            buffer[1] = *p++;
            p++;
            buffer[2] = *p++;
            s_index = param_addr(SeasonDay_Para);
            (void)nd_get_index_port(port, s_index, &num, 1);
            if (num > ND_TARIFF_MAX_SEASONS) {
                num = ND_TARIFF_MAX_SEASONS;
            }
            for (i = 0; i < num; i++) {
                s_index = param_addr((uint16_t)(addr + i));
                (void)nd_get_index_port(port, s_index, temp, 3);
                if (buffer[0] == temp[0] && buffer[1] == temp[1]
                    && buffer[2] != temp[2]) {
                    return -DAR_RW_REJECT;
                }
            }
            s_index = param_addr((uint16_t)(addr + (index - 1)));
            (void)nd_set_index_port(port, s_index, buffer, 3);
        }
        record_event_no_mesg_pro(instance, NULL, SeasonTabWrS, NULL, 1);
    } else {
        if (index > ND_TARIFF_MAX_DAY_TABLES || index == 0) {
            return -DAR_RW_REJECT;
        }
        if (oad == 0x4016u
            && nd_mbase_factor_mode(nd_mb_mbase(instance)) == false) {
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
            if (p[0] != TYPE_structure || p[1] != 3 || p[2] != TYPE_unsigned
                || p[4] != TYPE_unsigned || p[6] != TYPE_unsigned
                || p[3] > 23 || p[5] > 59 || p[7] == 0
                || p[7] > ND_TARIFF_MAX_FEES) {
                return (p[7] > ND_TARIFF_MAX_FEES) ? -DAR_TARIFF_NUM_EXCEED
                                                   : -DAR_RW_REJECT;
            }
            p += 3;
            buffer[i * 3] = *p++;
            p++;
            buffer[i * 3 + 1] = *p++;
            p++;
            buffer[i * 3 + 2] = *p++;
            entries[i].start = (uint16_t)(
                ((uint16_t)buffer[i * 3] << 8) | buffer[i * 3 + 1]);
            entries[i].value = buffer[i * 3 + 2];
        }
        if (tariff_flow_ok(buffer, num, 1) < 0) {
            return -DAR_RW_REJECT;
        }
        s_index = param_addr((uint16_t)(SeasonDay_Para + 3));
        (void)nd_get_index_port(port, s_index, &count, 1);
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
        for (i = num; i < ND_TARIFF_MAX_PERIODS; i++) {
            buffer[i * 3] = buffer[(num - 1) * 3];
            buffer[i * 3 + 1] = buffer[(num - 1) * 3 + 1];
            buffer[i * 3 + 2] = buffer[(num - 1) * 3 + 2];
        }
        if (oad == 0x4017u) {
            nd_sg698_read_oad(instance, id, temp, 114);
            s_index = param_addr(BeforSet_DayTab);
            (void)nd_set_index_port(port, s_index, temp, 114);
            temp[0] = TYPE_OAD;
            uint32_to_buf_msb(id, &temp[1]);
            s_index = param_addr(Set_DayTab_Oad);
            (void)nd_set_index_port(port, s_index, temp, 5);
        }
        s_index = param_addr((uint16_t)(addr + (index - 1)));
        (void)nd_set_index_port(port, s_index, buffer, 42);
        record_event_no_mesg_pro(instance, NULL, DayTabWrS, NULL, 1);
    }
    nd_mbase_Fee(nd_mb_mbase(instance)) |=
        F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
    return (int)(p - buf);
}

static int set_4116_balance(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t index = (uint8_t)(id & 0xFFu);
    uint8_t temp[20] = { 0 };
    uint8_t i, num;
    uint32_t s_index;

    if (index > 3) {
        return -DAR_RW_REJECT;
    }
    nd_sg698_read_oad(instance, 0x41160200, temp, 20);
    s_index = param_addr(BeforSet_Balance);
    (void)nd_set_index_port(port, s_index, temp, 20);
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

        p += 6;
        if ((day > 28 && day != 99) || day == 0
            || (mon > 23 && mon != 99)
            || ((day == 99 || mon == 99) && (day != 99 || mon != 99))) {
            return -DAR_OTHERS_ERROR;
        }
        pair[0] = day;
        pair[1] = mon;
        s_index = param_addr((uint16_t)(Balance_Time
                                        + (index == 0 ? i : index - 1)));
        (void)nd_set_index_port(port, s_index, pair, 2);
        if (index == 0) {
            memset(pair, 0xAA, 2);
            (void)nd_get_index_port(port, s_index, pair, 2);
        }
        if ((index == 0 && i == 0) || index == 1) {
            if (pair[0] != temp[5] || pair[1] != temp[7]) {
                nd_mbase_first_MbillDay_flag(nd_mb_mbase(instance)) = 0x5A;
                record_event_no_mesg_pro(instance, NULL, BillFreeze, NULL, 1);
            }
        }
    }
    record_event_no_mesg_pro(instance, NULL, BillDayWrS, NULL, 1);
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
    case 0x4002:
    case 0x4003:
        return -DAR_RW_REJECT;
    case 0x4001:
        return set_4001_address(ctx, req->oad, p);
    case 0x4004:
        return set_4004_location(ctx, req->oad, p);
    case 0x4007:
        return set_4007_lcd(ctx, req->oad, p);
    case 0x400C:
        if (index > 5) {
            return -DAR_OTHERS_ERROR;
        }
        if (index == 0) {
            static const uint8_t ids[] = { 0, 1, 2, 3, 4 };
            p += 2;
            for (uint8_t i = 0; i < 5; i++) {
                int dar = check_data_400c(p, ids[i]);
                if (dar != 0) {
                    return -dar;
                }
                p++;
                (void)nd_set_index_port(
                    stategrid_resource_port((stategrid_context_t *)ctx),
                    param_addr((uint16_t)(SeasonDay_Para + i)), p, 1);
                p++;
            }
        } else {
            int dar = check_data_400c(p, (uint8_t)(index - 1));
            if (dar != 0) {
                return -dar;
            }
            p++;
            (void)nd_set_index_port(
                stategrid_resource_port((stategrid_context_t *)ctx),
                param_addr((uint16_t)(SeasonDay_Para + (index - 1))), p, 1);
            p++;
        }
        nd_mbase_Fee(nd_mb_mbase(ctx)) |=
            F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
        return (int)(p - (uint8_t *)req->data);
    case 0x4011:
        return set_4011_holiday(ctx, req->oad, p);
    case 0x4014:
    case 0x4015:
    case 0x4016:
    case 0x4017:
        return set_tariff_table(ctx, req->oad, p);
    case 0x4112: {
        uint8_t timer[6] = { 0 };
        if (*p != 4) {
            return -DAR_TYPE_NOT_MATCH;
        }
        nd_sg698_read_oad(ctx, req->oad, timer, 3);
        (void)nd_set_index_port(
            stategrid_resource_port((stategrid_context_t *)ctx),
            param_addr(BeforSet_ActCom), timer, 3);
        nd_mbase_active_energy_cal_word(nd_mb_mbase(ctx)) = *(p + 2);
        (void)nd_set_offset_port(
            stategrid_resource_port((stategrid_context_t *)ctx),
            static_addr(nd_mb_offset_active_energy_cal_word()),
            (uint8_t *)&nd_mbase_active_energy_cal_word(nd_mb_mbase(ctx)), 1);
        record_event_no_mesg_pro(ctx, NULL, ActCombWrS, NULL, 1);
        return 0;
    }
    case 0x4116:
        return set_4116_balance(ctx, req->oad, p);
    case 0x4300:
        return set4300(ctx, req->oad, p, req->data_len);
    case 0x4400:
        return -DAR_RW_REJECT;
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
    uint32_t addr;

    (void)row;
    (void)rsp;
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    if (oad != 0x8000 || attribute != 0x02) {
        return -DAR_RW_REJECT;
    }
    if (index == 0x00) {
        p += 3;
        addr = param_addr(ImaxProtectValue);
        (void)nd_set_index_port(port, addr, p, 4);
        mem_swap_cpy((uint8_t *)&nd_mbase_I_Prot(m), p, 4);
        p += 4;
        p++;
        addr = param_addr(ImaxProtectTime);
        (void)nd_set_index_port(port, addr, p, 2);
        mem_swap_cpy((uint8_t *)&nd_mbase_Prot_time(m), p, 2);
        if (nd_mbase_imaxmin(m) > 0) {
            nd_mbase_imaxmin(m) = nd_mbase_Prot_time(m) * 60;
        }
        p += 2;
        return (int)(p - (uint8_t *)req->data);
    }
    if (index == 0x01) {
        p++;
        addr = param_addr(ImaxProtectValue);
        (void)nd_set_index_port(port, addr, p, 4);
        mem_swap_cpy((uint8_t *)&nd_mbase_I_Prot(m), p, 4);
        p += 4;
        return (int)(p - (uint8_t *)req->data);
    }
    if (index == 0x02) {
        p++;
        addr = param_addr(ImaxProtectTime);
        (void)nd_set_index_port(port, addr, p, 2);
        mem_swap_cpy((uint8_t *)&nd_mbase_Prot_time(m), p, 2);
        if (nd_mbase_imaxmin(m) > 0) {
            nd_mbase_imaxmin(m) = nd_mbase_Prot_time(m) * 60;
        }
        p += 2;
        return (int)(p - (uint8_t *)req->data);
    }
    return -DAR_RW_REJECT;
}

/* ------------------------------------------------------------ other SET */

static int set_f10103xx(void *instance, uint32_t id, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t index = (uint8_t)(id & 0xFFu);
    uint8_t count, maxnum, offset, i;
    uint8_t tempbuf[SecurityMode_EXData_LEN + 1] = { 0 };
    uint8_t *Ptmp = tempbuf;
    uint32_t s_index;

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
        s_index = param_addr(SecurityMode_EXData);
        (void)nd_set_index_port(port, s_index, tempbuf, SecurityMode_EXData_LEN);
    } else {
        if (p[0] != TYPE_structure || p[1] != 2 || p[2] != TYPE_OI
            || p[5] != TYPE_long_unsigned) {
            return -DAR_OTHERS_ERROR;
        }
        s_index = param_addr(SecurityMode_EXData);
        (void)nd_get_index_port(port, s_index, tempbuf, SecurityMode_EXData_LEN);
        offset = (uint8_t)(1 + (index - 1) * 4);
        tempbuf[offset++] = p[4];
        tempbuf[offset++] = p[3];
        tempbuf[offset++] = p[7];
        tempbuf[offset++] = p[6];
        (void)nd_set_index_port(port, s_index, tempbuf, SecurityMode_EXData_LEN);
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
    uint8_t i, num = 0, tempbuf[10] = { 0 }, Sequ = 0;
    uint16_t len = 0, displayid;
    uint32_t displayoad1 = 0, displayoad2 = 0, s_index;

    (void)row;
    (void)rsp;
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    switch (oad) {
    case 0xF100:
        if (attribute == 0x0E) {
            p++;
            s_index = param_addr(IrAuthenTime);
            (void)nd_set_index_port(port, s_index, p, 4);
            return (int)((p + 4) - (uint8_t *)req->data);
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
            tempbuf[0] = *p++;
            s_index = param_addr(SecurityMode_En);
            (void)nd_set_index_port(port, s_index, &tempbuf[0], 1);
            return (int)(p - (uint8_t *)req->data);
        }
        if (attribute == 0x03) {
            return set_f10103xx(ctx, req->oad, (uint8_t *)req->data);
        }
        break;
    case 0xF201:
    case 0xF202:
    case 0xF205:
    case 0xF207:
    case 0xF209:
        return -DAR_RW_REJECT;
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
                if (*p++ == 0) {
                    len = 4;
                } else {
                    len = 8;
                }
                mem_swap_cpy((uint8_t *)&displayoad1, p, 4);
                p += 4;
                if (len == 8) {
                    p++;
                    mem_swap_cpy((uint8_t *)&displayoad2, p, 4);
                    p += 4;
                }
                p++;
                Sequ = *p++;
                displayid = display_oad_to_id((unsigned char *)&displayoad1,
                                              (unsigned char *)&displayoad2,
                                              Sequ, (unsigned char)len);
                if (displayid == 0) {
                    return -DAR_OTHERS_ERROR;
                }
                s_index = param_addr((uint16_t)(
                    (oad == 0xF300 ? AutoDisplayList : KeyDisplayList)
                    + (index > 0 ? (index - 1) : i)));
                (void)nd_set_index_port(port, s_index, (uint8_t *)&displayid, 2);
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
                s_index = static_addr(oad == 0xF300
                    ? nd_mb_offset_lcd_autodis_list_num()
                    : nd_mb_offset_lcd_keydis_list_num());
                (void)nd_set_offset_port(port, s_index, count, 1);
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
                mem_swap_cpy((unsigned char *)&displayid, p, 2);
                if (displayid < 5 || displayid > 20) {
                    return -DAR_BUFFER_OVERFLOW;
                }
            }
            mem_swap_cpy(keep, p, 2);
            s_index = static_addr(oad == 0xF300
                ? nd_mb_offset_lcd_autodis_keep_sec()
                : nd_mb_offset_lcd_keydis_keep_sec());
            (void)nd_set_offset_port(port, s_index, (uint8_t *)keep, 2);
            p += 2;
            return (int)(p - (uint8_t *)req->data);
        }
        default:
            return -DAR_OTHERS_ERROR;
        }
    case 0xFFFF:
        if (attribute == 0x02) {
            tempbuf[0] = *p++;
            if ((tempbuf[0] == 0xAA
                 && nd_mbase_CoverOpenS_status(m) == ND_SG_EVENT_SET)
                || tempbuf[0] == 0xFB) {
                nd_mbase_factor_mode(m) = true;
            } else if (tempbuf[0] == 0x00) {
                nd_mbase_factor_mode(m) = false;
            } else {
                return -DAR_OTHERS_ERROR;
            }
            s_index = static_addr(nd_mb_offset_factor_mode());
            (void)nd_set_offset_port(
                port, s_index, (uint8_t *)&m->factor_mode,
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
    uint8_t timer_set[7], timer[7], time_js[7], timeout = 0, i;
    uint8_t tmpbuf[3] = { 0 };
    uint16_t temp = 0;
    uint32_t Temp32A, Temp32B, Temp32C, s_index;

    (void)id;
    rsp->no_reply = 1;
    if (SA_TYPE_GENERAL == SA_TYPE(req->sa)) {
        return -DAR_OTHERS_ERROR;
    }
    if (0x1C != *p++) {
        return -DAR_TYPE_NOT_MATCH;
    }
    if (req->security_choice == 0x01) {
        if (req->verification_choice != AUTH_SID_MAC) {
            return -DAR_UNAUTHORIZED;
        }
    } else if (req->security_choice == 0x00) {
        return -DAR_UNAUTHORIZED;
    }
    memset(timer_set, 0, sizeof(timer_set));
    timer_set[0] = p[3];
    timer_set[1] = p[2];
    timer_set[2] = (uint8_t)((((uint16_t)p[0] << 8) | p[1]) - 2000u);
    timer_set[3] = p[4];
    timer_set[4] = p[5];
    timer_set[5] = p[6];
    if (Time_Format_Check(&timer_set[3]) || Date_Format_Check(timer_set)) {
        return -DAR_OTHERS_ERROR;
    }
    if ((req->security_choice != 0x01) && (nd_mbase_boardadjtime(m) == 0xAA)) {
        return -DAR_OTHERS_ERROR;
    }
    rtc_get_from_tm(instance, timer);
    temp = timer[6];
    temp = (uint16_t)((temp << 8) + timer[5]);
    timer[5] = (uint8_t)(temp - 2000);
    Temp32A = GetTotalSec(timer);
    timer_set[0] = p[6];
    timer_set[1] = p[5];
    timer_set[2] = p[4];
    timer_set[3] = p[3];
    timer_set[4] = p[2];
    temp = *p;
    temp = (uint16_t)((temp << 8) + *(p + 1));
    if (temp >= 2100 || temp < 2000) {
        return -DAR_OTHERS_ERROR;
    }
    timer_set[5] = (uint8_t)(temp - 2000);
    Temp32B = GetTotalSec(timer_set);
    Temp32C = (Temp32A >= Temp32B) ? Temp32A - Temp32B : Temp32B - Temp32A;
    if (req->security_choice != 0x01) {
        if (Temp32C < nd_mbase_Limit_T_Min(m)) {
            return -DAR_OTHERS_ERROR;
        }
        if (Temp32C > nd_mbase_Limit_T_Max(m)) {
            s_index = param_addr(LastBroadcastTimeERR);
            (void)nd_get_index_port(port, s_index, tmpbuf, 3);
            struct tm *now = nd_sg_profile_time_mut((stategrid_context_t *)instance);
            if (tmpbuf[0] != (uint8_t)now->tm_year
                || tmpbuf[1] != (uint8_t)now->tm_mon
                || tmpbuf[2] != (uint8_t)now->tm_mday) {
                tmpbuf[0] = (uint8_t)now->tm_year;
                tmpbuf[1] = (uint8_t)now->tm_mon;
                tmpbuf[2] = (uint8_t)now->tm_mday;
                s_index = param_addr(LastBroadcastTimeERR);
                (void)nd_set_index_port(port, s_index, tmpbuf, 3);
                nd_mbase_RTCErrS_status(m) = 1;
            }
            return -DAR_OTHERS_ERROR;
        }
        if (timer_set[3] != timer[3]) {
            return -DAR_OTHERS_ERROR;
        }
        for (i = 0; i < 3; i++) {
            s_index = param_addr((uint16_t)(Balance_Time + i));
            (void)nd_get_index_port(port, s_index, time_js, 2);
            time_js[2] = time_js[1];
            time_js[3] = time_js[0];
            time_js[0] = 0;
            time_js[1] = 0;
            time_js[4] = timer[4];
            time_js[5] = timer[5];
            Temp32C = GetTotalSec(time_js);
            if (((Temp32A >= Temp32C) && (Temp32C >= Temp32B))
                || ((Temp32A <= Temp32C) && (Temp32C <= Temp32B))) {
                timeout = 1;
                break;
            }
        }
        if (timeout == 1) {
            return -DAR_OTHERS_ERROR;
        }
        nd_mbase_boardadjtime(m) = 0xAA;
    } else {
        if (Temp32C < nd_mbase_Limit_T_Min(m)) {
            return -DAR_OTHERS_ERROR;
        }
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
    int ret;

    (void)row;
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    oad = (uint16_t)(req->oad >> 16);
    method = (uint8_t)((req->oad >> 8) & 0xFFu);
    switch (oad) {
    case 0x4000:
        if (method == 127) {
            return action_4000_broadcast(ctx, req->oad, req, rsp);
        }
        break;
    case 0x4300:
        switch (method) {
        case 0x04:
            if (nd_mbase_factor_mode(m) == false) {
                return -DAR_UNAUTHORIZED;
            }
            ret = para_init(ctx);
            if (ret < 0 || meter_clr(ctx) == 0) {
                return -DAR_OTHERS_ERROR;
            }
            p += 7;
            return (int)(p - (uint8_t *)req->data);
        case 0x03:
            if (nd_mbase_factor_mode(m) == false) {
                if (req->time_tag_valid != 1 || req->time_tag[0] == 0) {
                    return -DAR_TIME_TAG_INVALID;
                }
            }
            if (nd_mbase_key_state(m) == false
                && nd_mbase_factor_mode(m) == false) {
                return -DAR_UNAUTHORIZED;
            }
            if (nd_mbase_factor_mode(m) == false) {
                record_event_no_mesg_pro(ctx, NULL, MeterClrS, NULL, 1);
            }
            if (meter_clr(ctx) == 0) {
                return -DAR_OTHERS_ERROR;
            }
            p++;
            return (int)(p - (uint8_t *)req->data);
        case 0x05:
            if (req->time_tag_valid != 1 || req->time_tag[0] == 0) {
                return -DAR_TIME_TAG_INVALID;
            }
            (void)event_clear_omd_add(ctx, req->oad, 0);
            nd_mbase_flag_event_clear(m) = 0x5A;
            (void)event_clr(ctx);
            p++;
            record_event_no_mesg_pro(ctx, NULL, EventClrS, NULL, 1);
            return (int)(p - (uint8_t *)req->data);
        default:
            return -DAR_OBJECT_UNDEF;
        }
    default:
        break;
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
    uint32_t OI, addr = 0, Alarm_min = 0;

    (void)row;
    (void)rsp;
    if (!nd_mb_valid(ctx)) {
        return -DAR_OTHERS_ERROR;
    }
    oad = (uint16_t)(req->oad >> 16);
    method = (uint8_t)((req->oad >> 8) & 0xFFu);
    switch (oad) {
    case 0x8000:
        if (method != 0x83
            && nd_mbase_mac_suspend_state(m) == true) {
            nd_mbase_cmd_errstate(m) = 0x8000;
            nd_mbase_cmd_dostate(m) = 0;
            return -DAR_METER_SUSPEND;
        }
        switch (method) {
        case 0x7F:
            if (!relay_time_tag_ok(ctx, req)) {
                return -DAR_TIME_TAG_INVALID;
            }
            nd_mbase_sta(m) |= F_RemoteAlarm;
            nd_mbase_cmd_errstate(m) = 0;
            nd_mbase_cmd_dostate(m) = 0x0020;
            return 1;
        case 0x80:
            if (!relay_time_tag_ok(ctx, req)) {
                return -DAR_TIME_TAG_INVALID;
            }
            nd_mbase_sta(m) &= (uint8_t)~F_RemoteAlarm;
            nd_mbase_cmd_errstate(m) = 0;
            nd_mbase_cmd_dostate(m) = 0x0010;
            return 1;
        case 0x81:
            if (!relay_time_tag_ok(ctx, req)) {
                return -DAR_TIME_TAG_INVALID;
            }
            nd_mbase_cmd_dostate(m) = 0;
            p += 5;
            mem_swap_cpy((uint8_t *)&OI, p, 4);
            if (OI != 0xF2050201u) {
                return -DAR_OTHERS_ERROR;
            }
            p += 5;
            Alarm_min = (uint32_t)(*p) * 60u;
            nd_mbase_limitmin(m) = 0;
            p += 2;
            mem_swap_cpy((uint8_t *)&nd_mbase_limitmin(m), p, 2);
            nd_mbase_limitmin(m) = nd_mbase_limitmin(m) * 60u;
            p += 3;
            relayon_type = *p++;
            if (nd_mbase_sta(m) & F_RemoteRelayOn) {
                nd_mbase_cmd_dostate(m) = 0;
                if (nd_mbase_limitmin(m) == 0) {
                    nd_mbase_cmd_errstate(m) = 0x0400;
                } else {
                    nd_mbase_cmd_errstate(m) = 0x0200;
                }
                return -DAR_OTHERS_ERROR;
            }
            if (nd_mbase_limitmin(m) == 0) {
                if (nd_mbase_sta(m)
                    & (F_RemoteRelayOff + F_RemoteRelayOnAllow
                       + F_RemoteGaoJing0 + F_RemoteGaoJing1)) {
                    Alarm_min = 0;
                }
                nd_mbase_sta(m) |= F_RemoteRelayOff;
                if (nd_mbase_sta(m) & F_RemoteRelayOnAllow) {
                    nd_mbase_sta(m) &= (uint8_t)~F_RemoteRelayOnAllow;
                }
                nd_mbase_cmd_dostate(m) = (Alarm_min == 0) ? 0x2000 : 0x1000;
            } else {
                if ((nd_mbase_sta(m) & F_RemoteRelayOff)
                    || (nd_mbase_sta(m) & F_RemoteRelayOnAllow)) {
                    nd_mbase_cmd_errstate(m) = 0x0080;
                    nd_mbase_cmd_dostate(m) = 0;
                    return -DAR_OTHERS_ERROR;
                }
                Alarm_min = 0;
                nd_mbase_sta(m) &= (uint8_t)~(F_RemoteGaoJing1 + F_RemoteGaoJing0);
                if (relayon_type == 0) {
                    nd_mbase_sta(m) |= F_RemoteGaoJing1;
                } else if (relayon_type == 1) {
                    nd_mbase_sta(m) |= F_RemoteGaoJing0;
                }
                nd_mbase_cmd_dostate(m) = 0x0800;
            }
            nd_mbase_alarmmin(m) = Alarm_min;
            addr = param_addr(ImaxProtectValue);
            (void)nd_get_index_port(port, addr, password, 4);
            mem_swap_cpy((uint8_t *)&nd_mbase_I_Prot(m), password, 4);
            addr = param_addr(ImaxProtectTime);
            (void)nd_get_index_port(port, addr, password, 2);
            mem_swap_cpy((uint8_t *)&nd_mbase_Prot_time(m), password, 2);
            if ((abs_u32(nd_mbase_current_l(m))
                 > (nd_mbase_I_Prot(m) / 10u))
                && (nd_mbase_I_Prot(m) != 0)) {
                nd_mbase_imaxmin(m) = nd_mbase_Prot_time(m);
                nd_mbase_imaxmin(m) = nd_mbase_imaxmin(m) * 60u;
                if (nd_mbase_cmd_dostate(m) != 0x1000) {
                    nd_mbase_cmd_dostate(m) = 0x0400;
                }
            } else {
                nd_mbase_imaxmin(m) = 0;
            }
            nd_mbase_cmd_errstate(m) = 0;
            nd_mbase_relay_do(m) = 0xA5;
            save_relay_state((stategrid_context_t *)ctx);
            return (int)(p - (uint8_t *)req->data);
        case 0x82:
        case 0x83:
            if (!relay_time_tag_ok(ctx, req)) {
                return -DAR_TIME_TAG_INVALID;
            }
            p += 5;
            mem_swap_cpy((uint8_t *)&OI, p, 4);
            p += 5;
            if (OI != 0xF2050201u) {
                return -DAR_OTHERS_ERROR;
            }
            if (method == 0x83) {
                memcpy(password, p + 3, 8);
                addr = param_addr(Meter_Password);
                (void)nd_get_index_port(port, addr, password_des, 8);
                if (mem_compare(password_des, password, 8) != 0
                    || nd_mbase_password_err_cnt(m) >= 3) {
                    if (nd_mbase_password_err_cnt(m) < 3) {
                        nd_mbase_password_err_cnt(m)++;
                    }
                    nd_mbase_cmd_errstate(m) = 0x2000;
                    nd_mbase_cmd_dostate(m) = 0;
                    return -DAR_UNAUTHORIZED;
                }
                nd_mbase_password_err_cnt(m) = 0;
            }
            if (*p == 0) {
                nd_mbase_sta(m) |= F_RemoteRelayOnAllow;
                nd_mbase_cmd_dostate(m) = 0x4000;
            } else {
                nd_mbase_sta(m) |= F_RemoteRelayOnDirect;
                nd_mbase_sta(m) &= (uint8_t)~F_RemoteRelayOnAllow;
                nd_mbase_cmd_dostate(m) = 0x8000;
            }
            nd_mbase_sta(m) &= (uint8_t)~(F_RemoteGaoJing0 + F_RemoteGaoJing1);
            p++;
            if (method == 0x83) {
                p += 10;
            }
            nd_mbase_sta(m) &= (uint8_t)~F_RemoteRelayOff;
            if (nd_mbase_imaxmin(m) > 0) {
                nd_mbase_imaxmin(m) = 0;
            }
            if (nd_mbase_alarmmin(m) > 0) {
                nd_mbase_alarmmin(m) = 0;
            }
            nd_mbase_cmd_errstate(m) = 0;
            nd_mbase_relay_do(m) = 0xA5;
            save_relay_state((stategrid_context_t *)ctx);
            return (int)(p - (uint8_t *)req->data);
        default:
            break;
        }
        break;
    case 0x8001:
        if (nd_mbase_mac_suspend_state(m) == true) {
            nd_mbase_cmd_errstate(m) = 0x8000;
            return -DAR_METER_SUSPEND;
        }
        switch (method) {
        case 0x7F:
            if (!relay_time_tag_ok(ctx, req)) {
                return -DAR_TIME_TAG_INVALID;
            }
            nd_mbase_alarmmin(m) = 0;
            nd_mbase_imaxmin(m) = 0;
            nd_mbase_limitmin(m) = 0;
            nd_mbase_sta(m) |= F_RemoteRelayOn;
            if (nd_mbase_metertype(m)
                & (F_RelayonAuto_En + F_ExternRelay_En)) {
                nd_mbase_sta(m) |= F_RemoteRelayOnDirect;
                nd_mbase_sta(m) &= (uint8_t)~F_RemoteRelayOnAllow;
            } else if (nd_mbase_sta(m)
                       & (F_RemoteRelayOff + F_RemoteGaoJing1
                          + F_RemoteGaoJing0)) {
                nd_mbase_sta(m) |= F_RemoteRelayOnAllow;
            }
            nd_mbase_sta(m) &= (uint8_t)~(F_RemoteRelayOff + F_RemoteGaoJing1
                                          + F_RemoteGaoJing0);
            nd_mbase_cmd_errstate(m) = 0;
            nd_mbase_cmd_dostate(m) = 0x0080;
            save_relay_state((stategrid_context_t *)ctx);
            return 1;
        case 0x80:
            if (!relay_time_tag_ok(ctx, req)) {
                return -DAR_TIME_TAG_INVALID;
            }
            nd_mbase_sta(m) &= (uint8_t)~F_RemoteRelayOn;
            nd_mbase_cmd_errstate(m) = 0;
            nd_mbase_cmd_dostate(m) = 0x0040;
            save_relay_state((stategrid_context_t *)ctx);
            return 1;
        default:
            return -DAR_RW_REJECT;
        }
    default:
        break;
    }
    return -DAR_RW_REJECT;
}

/* ------------------------------------------------------------ other ACT */

static void xor_data(uint8_t *a, uint8_t *b, uint16_t num)
{
    for (uint16_t i = 0; i < num; i++) {
        a[i] ^= b[i];
    }
}

static uint16_t byte2ushort(uint8_t *byte)
{
    return (uint16_t)(byte[1] + ((uint16_t)byte[0] << 8));
}

static uint32_t byte2uint(uint8_t *byte)
{
    return (uint32_t)byte[3] + ((uint32_t)byte[2] << 8)
           + ((uint32_t)byte[1] << 16) + ((uint32_t)byte[0] << 24);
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
    if (!byte2ushort(p + 17) || byte2ushort(p + 17) > 2000
        || (byte2ushort(p + 17) % 64) != 0 || p[3] != 0) {
        return -DAR_RW_REJECT;
    }
    result = p[5];
    for (i = 0; i < 3; i++) {
        uint8_t *ptr;
        if (i == 0) {
            ptr = BufA;
            cc16 = 16;
            cc32 = byte2uint(p + 7);
        } else if (i == 1) {
            ptr = RnBuf;
            cc16 = 64;
            cc32 = byte2uint(p + 12);
        } else {
            ptr = RtBuf;
            cc16 = byte2ushort(p + 17);
            cc32 = byte2uint(p + 12);
        }
        flash = (const uint8_t *)(uintptr_t)cc32;
        if ((cc32 > 0x03FFFFu) || p[7] || p[12]) {
            break;
        } else if (cc32 + cc16 > 0x03FFFFu + 1u) {
            memset(ptr, 0, cc16);
            memcpy(ptr, flash, 0x03FFFFu + 1u - cc32);
            ptr[0x03FFFFu + 1u - cc32] = 0x80;
        } else if ((cc32 < 0x03FFFFu) && (cc32 + cc16 > 0x03FFFFu)) {
            memset(ptr, 0, cc16);
            memcpy(ptr, flash, 0x03FFFFu - cc32);
            ptr[0x03FFFFu - cc32] = 0x80;
        } else {
            memcpy(ptr, flash, cc16);
        }
    }
    if (i != 3) {
        return -DAR_ADDRESS_ABNORMAL;
    }
    xor_data(BufA, BufA + 8, 8);
    for (i = 1; i < 4; i++) {
        xor_data(RnBuf, RnBuf + 16 * i, 16);
    }
    cc16 = (uint16_t)(cc16 / 4);
    for (i = 1; i < 4; i++) {
        xor_data(RtBuf, RtBuf + cc16 * i, cc16);
    }
    return (int)software_esam_check(instance, BufA, RnBuf, RtBuf, result,
                                    cc16, outbuf);
}

static int f101_m127(void *instance, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t *ptr = nd_sg_profile_scratch(instance);
    uint8_t i, count, maxnum;
    uint16_t oi, right, obj_oi, obj_right;
    uint32_t s_index;

    if (!nd_mb_valid(instance)) {
        return -DAR_OTHERS_ERROR;
    }
    if (p[0] != TYPE_structure || p[1] != 2) {
        return -DAR_OTHERS_ERROR;
    }
    p += 2;
    if (p[0] != TYPE_OI || p[3] != TYPE_long_unsigned) {
        return -DAR_OTHERS_ERROR;
    }
    obj_oi = buf_to_uint16_msb(p + 1);
    obj_right = buf_to_uint16_msb(p + 4);
    p += 4;
    ptr[0] = 0;
    s_index = param_addr(SecurityMode_EXData);
    (void)nd_get_index_port(port, s_index, ptr, SecurityMode_EXData_LEN);
    maxnum = (uint8_t)((SecurityMode_EXData_LEN - 1) / 4);
    count = *ptr++;
    if (count >= maxnum) {
        return -DAR_OTHERS_ERROR;
    }
    for (i = 0; i < count; i++) {
        oi = buf_to_uint16_lsb(ptr);
        right = buf_to_uint16_lsb(ptr + 2);
        if (oi == obj_oi) {
            if (right == obj_right) {
                return (int)(p - buf);
            }
            memcpy(ptr + 2, (uint8_t *)&obj_right, 2);
            s_index = param_addr(SecurityMode_EXData);
            (void)nd_set_index_port(port, s_index,
                                    nd_sg_profile_scratch(instance),
                                    SecurityMode_EXData_LEN);
            return (int)(p - buf);
        }
        ptr += 4;
    }
    memcpy(ptr, (uint8_t *)&obj_oi, 2);
    memcpy(ptr + 2, (uint8_t *)&obj_right, 2);
    nd_sg_profile_scratch(instance)[0]++;
    s_index = param_addr(SecurityMode_EXData);
    (void)nd_set_index_port(port, s_index, nd_sg_profile_scratch(instance),
                            SecurityMode_EXData_LEN);
    return (int)(p - buf);
}

static int f101_m128(void *instance, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t *ptr = nd_sg_profile_scratch(instance);
    uint8_t i, count, maxnum;
    uint16_t oi, tmp_oi;
    uint32_t s_index;

    if (!nd_mb_valid(instance)) {
        return -DAR_OTHERS_ERROR;
    }
    if (p[0] != TYPE_OI) {
        return -DAR_OTHERS_ERROR;
    }
    p++;
    oi = buf_to_uint16_msb(p);
    p += 2;
    ptr[0] = 0;
    s_index = param_addr(SecurityMode_EXData);
    (void)nd_get_index_port(port, s_index, ptr, SecurityMode_EXData_LEN);
    maxnum = (uint8_t)((SecurityMode_EXData_LEN - 1) / 4);
    count = *ptr++;
    if (count == 0 || count > maxnum) {
        return -DAR_OTHERS_ERROR;
    }
    for (i = 0; i < count; i++) {
        tmp_oi = buf_to_uint16_lsb(ptr);
        if (tmp_oi == oi) {
            break;
        }
        ptr += 4;
    }
    if (i == count) {
        return -DAR_OTHERS_ERROR;
    }
    {
        uint8_t *base = nd_sg_profile_scratch(instance);
        size_t move_len = (size_t)(base + SecurityMode_EXData_LEN - ptr);
        base[0]--;
        if (move_len > 4u) {
            memmove(ptr, ptr + 4, move_len - 4u);
        }
        memset(base + SecurityMode_EXData_LEN - 4, 0, 4);
    }
    s_index = param_addr(SecurityMode_EXData);
    (void)nd_set_index_port(port, s_index, nd_sg_profile_scratch(instance),
                            SecurityMode_EXData_LEN);
    return (int)(p - buf);
}

static int f101_m129(void *instance, uint8_t *buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t *p = buf;
    uint8_t *ptr = nd_sg_profile_scratch(instance);
    uint8_t i, count, num, write_flag, noadd_flag;
    uint16_t len, oi, right, obj_oi, obj_right;
    uint32_t s_index;

    if (!nd_mb_valid(instance)) {
        return -DAR_OTHERS_ERROR;
    }
    if (p[0] != TYPE_array) {
        return -DAR_OTHERS_ERROR;
    }
    p++;
    ptr[0] = 0;
    s_index = param_addr(SecurityMode_EXData);
    (void)nd_get_index_port(port, s_index, ptr, SecurityMode_EXData_LEN);
    num = *p++;
    count = *ptr++;
    len = (uint16_t)(count * 4 + 1);
    write_flag = 0;
    if (len > SecurityMode_EXData_LEN) {
        return -DAR_OTHERS_ERROR;
    }
    while (num--) {
        noadd_flag = 0;
        ptr = nd_sg_profile_scratch(instance) + 1;
        p += 2;
        if (p[0] != TYPE_OI || p[3] != TYPE_long_unsigned) {
            return -DAR_OTHERS_ERROR;
        }
        obj_oi = buf_to_uint16_msb(p + 1);
        p += 4;
        obj_right = buf_to_uint16_msb(p);
        p += 2;
        for (i = 0; i < count; i++) {
            oi = buf_to_uint16_lsb(ptr);
            right = buf_to_uint16_lsb(ptr + 2);
            if (oi == obj_oi) {
                if (right != obj_right) {
                    memcpy(ptr + 2, (uint8_t *)&obj_right, 2);
                    write_flag = 1;
                }
                noadd_flag = 1;
                break;
            }
            ptr += 4;
        }
        if (noadd_flag == 0) {
            count++;
            len = (uint16_t)(count * 4 + 1);
            if (len > SecurityMode_EXData_LEN) {
                return -DAR_OTHERS_ERROR;
            }
            memcpy(ptr, (uint8_t *)&obj_oi, 2);
            memcpy(ptr + 2, (uint8_t *)&obj_right, 2);
            write_flag = 1;
        }
    }
    if (write_flag == 1) {
        nd_sg_profile_scratch(instance)[0] = count;
        s_index = param_addr(SecurityMode_EXData);
        (void)nd_set_index_port(port, s_index, nd_sg_profile_scratch(instance),
                                SecurityMode_EXData_LEN);
        return (int)(p - buf);
    }
    return (int)(p - buf);
}

static int connect_failure(void *instance, uint8_t *req_buf,
                           nd_dl698_object_rsp_t *rsp)
{
    const nd_dl698_object_req_t *req = rsp->req;
    uint8_t client_index, temp[42] = { 0 };
    uint8_t *p_req = req_buf;
    uint8_t *p_res = &rsp->data[rsp->length];
    uint8_t *p_res_tmp = p_res;
    uint8_t channel = 0;

    if (req->channel < FR_698_CHL_NUM) {
        channel = req->channel;
    }
    if (*p_req++ != 0) {
        return -DAR_OTHERS_ERROR;
    }
    client_index = CA_TYPE_TER(req->ca) ? 1 : 0;
    (nd_mbase_connect_timeout(nd_mb_mbase(instance)))[channel][client_index] = 0;
    (nd_mbase_esam_connect_timeout(nd_mb_mbase(instance)))[channel][client_index] = 0;
    p_res = p_res + 2;
    *p_res++ = TYPE_date_time_s;
    rtc_get_from_tm(instance, temp);
    mem_swap_cpy(p_res, temp, 7);
    p_res += 7;
    rsp->length = (uint16_t)(rsp->length + (uint16_t)(p_res - p_res_tmp));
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
    mem_swap_cpy((uint8_t *)addr, p, 4);
    p += 4;
    len2 = *p++;
    mem_swap_cpy((uint8_t *)txlen, p, 2);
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

int nd_obj_action_other(void *ctx, const nd_obj_row_t *row,
                        const nd_dl698_object_req_t *req,
                        nd_dl698_object_rsp_t *rsp)
{
    void *port = stategrid_resource_port((stategrid_context_t *)ctx);
    struct mbase_control_block_t *m = nd_mb_mbase(ctx);
    struct fifo_t out = { rsp->data, 0, 0, rsp->capacity };
    struct fifo_t *cache = &out;
    uint8_t *buf = (uint8_t *)req->data;
    uint16_t buf_size = req->data_len;
    uint8_t *apdu_rx = buf;
    uint8_t esam_inf[45] = { 0 };
    uint8_t method, buffer[162], keybuf[162], len = 0;
    uint16_t oad, pageid = 0, txlen = 0;
    int rxlen = 0, ret = 0;
    int16_t complen;
    uint8_t *p = buf, disp_sequ = 0;
    uint32_t temp = 0, s_index = 0, addr = 0, displayid = 0;
    uint32_t displayoad1 = 0, displayoad2 = 0;
    uint8_t *ptr_tmp = nd_sg_profile_scratch(ctx);
    uint8_t tmp_len = 0;
    uint8_t *p_tx = cache->buf_ptr;
    uint8_t *p_data;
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
            cache->wr = (uint16_t)(cache->wr + 2);
            p_tx[cache->wr++] = TYPE_structure;
            p_tx[cache->wr++] = 1;
            p_tx[cache->wr++] = TYPE_octet_string;
            if (complen <= 127) {
                p_tx[cache->wr++] = (uint8_t)complen;
            } else if (complen <= 0xff) {
                p_tx[cache->wr++] = 0x81;
                p_tx[cache->wr++] = (uint8_t)complen;
            } else {
                p_tx[cache->wr++] = 0x82;
                p_tx[cache->wr++] = (uint8_t)(complen >> 8);
                p_tx[cache->wr++] = (uint8_t)complen;
            }
            memcpy(&p_tx[cache->wr], ptr_tmp, (size_t)complen);
            cache->wr = (uint16_t)(cache->wr + complen);
            rsp->length = cache->wr;
            return 22;
        }
        return -DAR_OTHERS_ERROR;
    case 0xF100:
        if (method == 0x03) {
            p++;
            memcpy((uint8_t *)&addr, p, 4);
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
            cache->wr = (uint16_t)(cache->wr + 2);
            cache->buf_ptr[cache->wr++] = TYPE_octet_string;
            if (rxlen <= 127) {
                cache->buf_ptr[cache->wr++] = (uint8_t)rxlen;
            } else if (rxlen <= 0xFF) {
                cache->buf_ptr[cache->wr++] = 0x81;
                cache->buf_ptr[cache->wr++] = (uint8_t)rxlen;
            }
            memcpy(&cache->buf_ptr[cache->wr], &keybuf[2], (size_t)rxlen);
            cache->wr = (uint16_t)(cache->wr + (uint16_t)rxlen);
            rsp->length = cache->wr;
            return (int)(p - buf);
        } else if (method == 0x04) {
            displayoad2 = 0;
            ret = esam_write_request(ctx, &p, buf_size, buf, buffer, keybuf,
                                     &addr, &txlen);
            mem_swap_cpy((uint8_t *)&displayoad2, buffer, 4);
            if (ret < 0) {
                return -DAR_OTHERS_ERROR;
            }
            tmp_len = buffer[4];
            p_data = &buffer[5];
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
                (void)nd_set_index_port(port, s_index, p_data, 6);
                break;
            case 0x401C0200:
                if (tmp_len != 3) {
                    return -DAR_TYPE_NOT_MATCH;
                }
                break;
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
            if ((client_index == 0) && (channel != FR_698_CHL_IR)) {
                return -DAR_OTHERS_ERROR;
            }
            if ((client_index == 1) && (channel == FR_698_CHL_IR)) {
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
            cache->buf_ptr[cache->wr++] = 0;
            cache->buf_ptr[cache->wr++] = 1;
            cache->buf_ptr[cache->wr++] = TYPE_structure;
            cache->buf_ptr[cache->wr++] = 4;
            cache->buf_ptr[cache->wr++] = TYPE_octet_string;
            cache->buf_ptr[cache->wr++] = 6;
            memcpy(&cache->buf_ptr[cache->wr], &keybuf[2], 6);
            cache->wr = (uint16_t)(cache->wr + 6);
            cache->buf_ptr[cache->wr++] = TYPE_octet_string;
            cache->buf_ptr[cache->wr++] = 8;
            memcpy(&cache->buf_ptr[cache->wr], &keybuf[16], 8);
            cache->wr = (uint16_t)(cache->wr + 8);
            cache->buf_ptr[cache->wr++] = TYPE_octet_string;
            cache->buf_ptr[cache->wr++] = 8;
            memcpy(&cache->buf_ptr[cache->wr], &buffer[0], 8);
            cache->wr = (uint16_t)(cache->wr + 8);
            cache->buf_ptr[cache->wr++] = TYPE_RN;
            cache->buf_ptr[cache->wr++] = 8;
            memcpy(&cache->buf_ptr[cache->wr], &keybuf[24], 8);
            cache->wr = (uint16_t)(cache->wr + 8);
            nd_mbase_esam_power_close_dly(m) = 60;
            rsp->length = cache->wr;
            return (int)(p - buf);
        } else if (method == 0x0C) {
            if ((client_index == 0) && (channel != FR_698_CHL_IR)) {
                return -DAR_OTHERS_ERROR;
            }
            if ((client_index == 1) && (channel == FR_698_CHL_IR)) {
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
            mem_swap_cpy((uint8_t *)&temp, buffer, 4);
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
        if (method == 127) {
            p = p + 3;
            mem_swap_cpy((uint8_t *)&temp, p, 4);
            p = p + 5;
            if (temp != 0xF2010201u) {
                return -DAR_OBJECT_NOT_EXIST;
            }
            if (*p > 10 || *(p + 1) != 2 || *(p + 2) != 8 || *(p + 3) != 1
                || *(p + 4) != 0) {
                return -DAR_BUFFER_OVERFLOW;
            }
            nd_mbase_baud_chg(m) = 0;
            if (nd_mbase_Baut_rs485(m) != *p) {
                nd_mbase_Baut_rs485(m) = *p;
                nd_mbase_baud_chg(m) = 0x01;
                s_index = static_addr(nd_mb_offset_baut_rs485());
                (void)nd_set_offset_port(port, s_index,
                                         (uint8_t *)&m->Baut_rs485, 1);
            }
            p = p + 7;
        } else {
            return -DAR_RW_REJECT;
        }
        return (int)(p - buf);
    case 0xF202:
        if (method == 127) {
            p = p + 13;
            return -DAR_COMM_SPEED_CANNOT_CHANGE;
        }
        return -DAR_RW_REJECT;
    case 0xF205:
        if (method == 127) {
            p = p + 3;
            mem_swap_cpy((uint8_t *)&temp, p, 4);
            p = p + 5;
            if (temp != 0xF2050201u) {
                return -DAR_OBJECT_NOT_EXIST;
            }
            if (*p != 0 && *p != 1) {
                return -DAR_BUFFER_OVERFLOW;
            }
            nd_mbase_relay_ctl_mode(m) = *p++;
        } else {
            return -DAR_RW_REJECT;
        }
        return (int)(p - buf);
    case 0xF207:
        if (method == 127) {
            p = p + 3;
            mem_swap_cpy((uint8_t *)&temp, p, 4);
            p = p + 5;
            if (temp != 0xF2070201u) {
                return -DAR_OBJECT_NOT_EXIST;
            }
            if (*p != F_PortSec && *p != F_PortTouCut) {
                return -DAR_OTHERS_ERROR;
            }
            nd_mbase_MulPortMode(m) = *p++;
            if (F_PortTouCut == nd_mbase_MulPortMode(m)) {
                opreate_second_pluse(3);
            } else {
                opreate_second_pluse(1);
            }
        } else {
            return -DAR_RW_REJECT;
        }
        return (int)(p - buf);
    case 0xF209:
        if (method == 128) {
            p = p + 3;
            mem_swap_cpy((uint8_t *)&temp, p, 4);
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
                    s_index = static_addr(nd_mb_offset_baut_plc());
                    (void)nd_set_offset_port(port, s_index,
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
            p = p + 2;
            if (*p == TYPE_CSD) {
                if (*(p + 1) == 0) {
                    len = 4;
                } else if (*(p + 1) == 1) {
                    len = 8;
                } else {
                    return -1;
                }
            } else {
                return -1;
            }
            p = p + 2;
            if (len == 4) {
                mem_swap_cpy((uint8_t *)&displayoad1, p, 4);
            } else {
                mem_swap_cpy((uint8_t *)&displayoad1, p, 4);
                p = p + 5;
                mem_swap_cpy((uint8_t *)&displayoad2, p, 4);
            }
            p = p + 5;
            disp_sequ = *p;
            p = p + 2;
            displayid = display_oad_to_id((unsigned char *)&displayoad1,
                                          (unsigned char *)&displayoad2,
                                          disp_sequ, len);
            if (displayid == 0) {
                return -DAR_BUFFER_OVERFLOW;
            }
            nd_mbase_Page_ID(m) = displayid;
            mem_swap_cpy((uint8_t *)&nd_mbase_AutoInv(m), p, 2);
            p = p + 2;
            nd_mbase_AutoInv(m) += 1;
            nd_mbase_BackLightTmr(m) =
                (uint32_t)(nd_mbase_lcd_checkdis_keep_sec(m) + 1);
            return (int)(p - buf);
        case 0x06:
            nd_mbase_AutoPtr(m) = 0xFF;
            nd_mbase_Page_ID(m) = 0xFFFF;
            p++;
            mem_swap_cpy((uint8_t *)&nd_mbase_AutoInv(m), p, 2);
            p = p + 2;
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
