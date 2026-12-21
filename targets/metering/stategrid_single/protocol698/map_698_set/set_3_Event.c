#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "resource_ids.h"
#include "components/core/types/type_def.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "cpu_surport.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/freeze_applications.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "targets/metering/stategrid_single/protocol698/resource_map.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"
#include "components/core/utils/utils.h"

int set_event_report_flag_mode(void *instance, uint32_t oad, uint8_t value, uint8_t mode)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct record_storage_id_info_t record_id_info;
    uint32_t AddrID;
    int ret;

    ret = get_record_id_info(instance, oad, &record_id_info);
    if (ret <= 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    if (mode == 0) {
        AddrID = record_id_info.rpt_flag;
        if (value > 3) {
            return -DAR_OTHERS_ERROR;
        }
    } else {
        AddrID = record_id_info.rpt_mode;
        if (value > 1) {
            return -DAR_OTHERS_ERROR;
        }
    }
    if (nd_set_index_port(port, AddrID, &value, 1) <= 0) {
        return -DAR_OTHERS_ERROR;
    }
    return 1;
}

int fr_set_event_report_flag_mode(void *instance, uint32_t oad, uint8_t *buf, uint8_t mode)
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
    return (p - buf);
}

int set_event_obj(void *instance, uint32_t oad, uint8_t *buf, uint8_t *dar)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t i, num, maxnum, Schem;
    uint8_t tempbuf[200];
    uint8_t *p = buf;
    uint8_t *oadlist = tempbuf;
    uint16_t CaptureLen;
    uint32_t oad_tmp;
    uint8_t *apdu_cache = ((stategrid_context_t *)instance)->apdu_cache;
    struct record_storage_id_info_t info;
    int ret;

    if (get_OAD_Index(oad) != 0) {
        return -DAR_RW_REJECT;
    }
    if ((get_OAD_OI(oad) == 0x3013) && (nd_mbase_key_state(nd_mb_mbase(instance)) == false)) {
        *dar = DAR_RW_REJECT;
        return -DAR_RW_REJECT;
    }
    ret = get_record_id_info(instance, oad, &info);
    if (ret < 0) {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_OBJECT_NOT_EXIST;
    }
    CaptureLen = info.capture_len;
    maxnum = (CaptureLen - 1) / 4;
    p++;
    num = *p++;
    if (num > maxnum) {
        return DAR_OTHERS_ERROR;
    }
    *oadlist++ = num;
    for (i = 0; i < num; i++) {
        p++;
        oad_tmp = buf_to_uint32_msb(p);
        Schem = get_OAD_Schem(oad_tmp);
        if (Schem < 1 || Schem > 4) {
            *dar = DAR_OTHERS_ERROR;
            return -DAR_OTHERS_ERROR;
        }
        if (nd_obj_oi_meter_type_valid(instance, get_OAD_OI(oad_tmp)) < 0 || nd_size(instance, apdu_cache, ignore_OAD_Schem(oad_tmp)) < 0) {
            return -DAR_RW_REJECT;
        }
        memcpy(oadlist, p, 4);
        oadlist += 4;
        p += 4;
    }
    if (event_record_size_sectors(instance, tempbuf, oad) <= 0) {
        return -DAR_BUFFER_OVERFLOW;
    }
    nd_set_index_port(port, info.capture_index, tempbuf, (1 + num * 4));
    modify_capture_clr_pro(instance, oad);
    stategrid_report_3320_list_confirmed_all_channel(instance, oad);
    return (p - buf);
}

int set_struct_event_para_t(void *instance, uint32_t oad, uint8_t *buf, uint8_t *dar)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct event_para_pack_t para_pack;
    uint8_t *p = buf;
    uint8_t i, count, index = (uint8_t)oad;
    uint16_t s_len;
    uint32_t s_index;

    memset((uint8_t *)&para_pack, 0, sizeof(para_pack));
    if (get_event_para_pack(instance, oad, &para_pack) < 0 || (oad & 0xFFFF0000u) == 0x30110000u) {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_OTHERS_ERROR;
    }
    count = para_pack.para_num;
    if (index > count) {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_OTHERS_ERROR;
    }
    if (index == 0) {
        if (p[0] != TYPE_structure || p[1] != count) {
            *dar = DAR_OTHERS_ERROR;
            return -DAR_OTHERS_ERROR;
        }
        p += 2;
        for (i = 0; i < count; i++) {
            if (*p != para_pack.event_para[i].tag) {
                *dar = DAR_OTHERS_ERROR;
                return -DAR_OTHERS_ERROR;
            }
            p++;
            mem_swap_cpy((uint8_t *)para_pack.event_para[i].ctrlblock_para, p, para_pack.event_para[i].datalen);
            p += para_pack.event_para[i].datalen;
        }
    } else {
        i = index - 1;
        if (*p != para_pack.event_para[i].tag) {
            *dar = DAR_OTHERS_ERROR;
            return -DAR_OTHERS_ERROR;
        }
        p++;
        mem_swap_cpy((uint8_t *)para_pack.event_para[i].ctrlblock_para, p, para_pack.event_para[i].datalen);
        p += para_pack.event_para[i].datalen;
    }
    s_index = ((uint32_t)(RES_DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + nd_mb_offset_over_current_threshold());
    s_len = nd_mb_offset_zero_line_errs_duration_para() - nd_mb_offset_over_current_threshold() + sizeof(nd_mbase_ZeroLineErrS_duration_para(nd_mb_mbase(instance)));
    nd_set_offset_port(port, s_index, (uint8_t *)&nd_mbase_OverCurrent_threshold(nd_mb_mbase(instance)), s_len);
    *dar = DAR_SUCCESS;
    return (p - buf);
}

int SET_3_Event(void *instance, uint32_t id, uint8_t *buf, void *ctx)
{
    uint16_t OI;
    uint8_t attr, dar = 0;
    (void)ctx;

    if (!nd_mb_valid(instance)) {
        return -DAR_OTHERS_ERROR;
    }
    OI = get_OAD_OI(id);
    attr = get_OAD_Attribute(id);
    if ((OI >= 0x3000 && OI <= 0x3008) || OI == 0x300B) {
        if (attr == 2) return set_event_obj(instance, id, buf, &dar);
        if (attr == 5) return set_struct_event_para_t(instance, id, buf, &dar);
        if (attr == 11) return fr_set_event_report_flag_mode(instance, id, buf, 0);
        if (attr == 15) return fr_set_event_report_flag_mode(instance, id, buf, 1);
    } else {
        if (attr == 3) return set_event_obj(instance, id, buf, &dar);
        if (attr == 6) return set_struct_event_para_t(instance, id, buf, &dar);
        if (attr == 8) return fr_set_event_report_flag_mode(instance, id, buf, 0);
        if (attr == 11) return fr_set_event_report_flag_mode(instance, id, buf, 1);
    }
    return -DAR_RW_REJECT;
}
