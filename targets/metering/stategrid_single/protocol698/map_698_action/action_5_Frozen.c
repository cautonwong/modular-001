#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/protocol/dl698/nd698_types.h"
#include "targets/metering/stategrid_single/protocol698/nd698_core.h"
#include "components/profiles/stategrid_single/object/nd_obj_meter_type.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/freeze_applications.h"
#include "targets/metering/stategrid_single/protocol698/resource_map.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/core/utils/utils.h"


static int freeze_add_capture(void *instance, uint32_t oad, uint8_t *buf, uint8_t *dar, int multi)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t add_num = 0, num, maxnum, scheme, offset;
    uint8_t tempbuf[200], period_buf[3 * 8], depth_buf[1 + 2 * 15];
    uint8_t *p = buf;
    uint16_t period, depth, OI, CaptureLen, PeriodLen, DepthLen;
    uint32_t CaptureId, PeriodId, DepthId;
    uint32_t capture_oad;
    uint8_t *apdu_cache = ((stategrid_context_t *)instance)->apdu_cache;
    struct record_storage_id_info_t record_id_info;
    int ret;

    ret = get_record_id_info(instance, oad, &record_id_info);
    if (ret <= 0) {
        return -DAR_OBJECT_NOT_EXIST;
    }
    CaptureId = record_id_info.capture_index;
    PeriodId = record_id_info.period_index;
    DepthId = record_id_info.depth_index;
    CaptureLen = record_id_info.capture_len;
    PeriodLen = record_id_info.period_len;
    DepthLen = record_id_info.depth_len;
    maxnum = (CaptureLen - 1) / 4;
    OI = (uint16_t)(oad >> 16);
    memset(period_buf, 0, sizeof(period_buf));
    memset(depth_buf, 0, sizeof(depth_buf));
    memset(tempbuf, 0, sizeof(tempbuf));

    if (multi) {
        if (*p++ != TYPE_array) {
            *dar = DAR_OTHERS_ERROR;
            return -DAR_OTHERS_ERROR;
        }
        add_num = *p++;
        nd_get_index_port(port, CaptureId, tempbuf, CaptureLen);
        num = (uint8_t)(tempbuf[0] + add_num);
        if (num > maxnum) {
            *dar = DAR_OTHERS_ERROR;
            return -DAR_BUFFER_OVERFLOW;
        }
        nd_get_index_port(port, PeriodId, period_buf, PeriodLen);
        nd_get_index_port(port, DepthId, depth_buf, DepthLen);
    } else {
        uint8_t *oadlist;
        if (p[0] != TYPE_structure || p[1] != 3 || p[2] != TYPE_long_unsigned || p[5] != TYPE_OAD || p[10] != TYPE_long_unsigned) {
            *dar = DAR_OTHERS_ERROR;
            return -DAR_OTHERS_ERROR;
        }
        p += 3;
        period = buf_to_uint16_msb(p);
        p += 3;
        capture_oad = buf_to_uint32_msb(p);
        if (nd_obj_oi_meter_type_valid(instance, get_OAD_OI(capture_oad)) < 0 || nd_size(instance, apdu_cache, ignore_OAD_Schem(capture_oad)) < 0 || check_oad(capture_oad) < 0) {
            return -DAR_RW_REJECT;
        }
        p += 5;
        depth = buf_to_uint16_msb(p);
        p += 2;
        scheme = (uint8_t)((capture_oad >> 13) & 0x07);
        nd_get_index_port(port, CaptureId, tempbuf, CaptureLen);
        oadlist = tempbuf;
        num = *oadlist++;
        nd_get_index_port(port, PeriodId, period_buf, PeriodLen);
        nd_get_index_port(port, DepthId, depth_buf, DepthLen);
        if (num > maxnum || true != period_check1(OI, &period) || true != period_check2(scheme, period, period_buf)) {
            *dar = DAR_OTHERS_ERROR;
            return -DAR_OTHERS_ERROR;
        }
        if (false == capture_check(capture_oad, tempbuf)) {
            *dar = DAR_RW_REJECT;
            return -DAR_RW_REJECT;
        }
        offset = scheme * 3;
        uint16_to_buf_msb(period, period_buf + offset + 1);
        period_buf[offset]++;
        offset = num * 4;
        uint32_to_buf_msb(capture_oad, tempbuf + offset + 1);
        tempbuf[0]++;
        if (0x5002 == OI) {
            offset = scheme * 2;
            if (period_buf[scheme * 3] > 1 && depth != buf_to_uint16_msb(depth_buf + offset)) {
                *dar = DAR_OTHERS_ERROR;
                return -DAR_OTHERS_ERROR;
            }
        } else {
            if (0 != scheme || (period_buf[0] > 1 && depth != buf_to_uint16_msb(depth_buf))) {
                *dar = DAR_OTHERS_ERROR;
                return -DAR_OTHERS_ERROR;
            }
            offset = 0;
        }
        uint16_to_buf_msb(depth, depth_buf + offset);
    }

    while (multi && add_num--) {
        if (p[0] != TYPE_structure || p[1] != 3 || p[2] != TYPE_long_unsigned || p[5] != TYPE_OAD || p[10] != TYPE_long_unsigned) {
            *dar = DAR_OTHERS_ERROR;
            return -DAR_OTHERS_ERROR;
        }
        p += 3;
        period = buf_to_uint16_msb(p);
        p += 3;
        capture_oad = buf_to_uint32_msb(p);
        p += 5;
        depth = buf_to_uint16_msb(p);
        p += 2;
        if (nd_size(instance, apdu_cache, ignore_OAD_Schem(capture_oad)) < 0) {
            return -DAR_RW_REJECT;
        }
        scheme = (uint8_t)((capture_oad >> 13) & 0x07);
        if (true != period_check1(OI, &period) || true != period_check2(scheme, period, period_buf) || false == capture_check(capture_oad, tempbuf)) {
            *dar = DAR_OTHERS_ERROR;
            return -DAR_OTHERS_ERROR;
        }
        offset = scheme * 3;
        uint16_to_buf_msb(period, period_buf + offset + 1);
        period_buf[offset]++;
        offset = tempbuf[0] * 4;
        uint32_to_buf_msb(capture_oad, tempbuf + offset + 1);
        tempbuf[0]++;
        if (0x5002 == OI) {
            offset = scheme * 2;
            if (period_buf[scheme * 3] > 1 && depth != buf_to_uint16_msb(depth_buf + offset)) {
                *dar = DAR_OTHERS_ERROR;
                return -DAR_OTHERS_ERROR;
            }
        } else {
            if (0 != scheme || (period_buf[0] > 1 && depth != buf_to_uint16_msb(depth_buf))) {
                *dar = DAR_OTHERS_ERROR;
                return -DAR_OTHERS_ERROR;
            }
            offset = 0;
        }
        uint16_to_buf_msb(depth, depth_buf + offset);
    }

    if (freeze_record_size_sectors(instance, tempbuf, depth_buf, oad) <= 0) {
        return -DAR_BUFFER_OVERFLOW;
    }
    nd_set_index_port(port, PeriodId, period_buf, PeriodLen);
    nd_set_index_port(port, CaptureId, tempbuf, CaptureLen);
    nd_set_index_port(port, DepthId, depth_buf, DepthLen);
    if (modify_capture_clr_pro(instance, oad) < 0) {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_OTHERS_ERROR;
    }
    return (int)(p - buf);
}

int freeze_delete_one_capture(void *instance, uint32_t oad, uint8_t* buf, uint8_t* dar)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t i, num, maxnum, scheme, offset;
    uint8_t tempbuf[200], period_buf[3 * 8],depth_buf[1 + 2 * 15];
//    uint8_t* tmp0, * tmp1;
    uint8_t* p = buf;
    uint8_t* oadlist = tempbuf;
    uint16_t  OI, CaptureLen, PeriodLen,DepthLen;//period, depth,
    uint32_t CaptureId, PeriodId, DepthId;
    uint32_t capture_oad, temp_oad;
    uint8_t modify_capture = 1;

    struct record_storage_id_info_t  record_id_info;
    int ret;

    ret = get_record_id_info(instance, oad, &record_id_info);
    if (ret <= 0)
    {
        return -DAR_OBJECT_NOT_EXIST;
    }

    CaptureId = record_id_info.capture_index;
    PeriodId = record_id_info.period_index;
    DepthId = record_id_info.depth_index;
    CaptureLen = record_id_info.capture_len;
    PeriodLen = record_id_info.period_len;
    DepthLen = record_id_info.depth_len;
    maxnum = (CaptureLen - 1) / 4;

    OI = (uint16_t)(oad >> 16);

    memset(period_buf, 0, sizeof(period_buf));
    memset(depth_buf, 0, sizeof(depth_buf));
    memset(tempbuf, 0, sizeof(tempbuf));

    if ((*p++ != TYPE_OAD))
    {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_OTHERS_ERROR;
    }


    // 周期
    nd_get_index_port(port, PeriodId, &period_buf[0], PeriodLen);

    ret = nd_get_index_port(port, CaptureId, &tempbuf[0], CaptureLen);
    if (ret < 0)
    {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_OTHERS_ERROR;
    }

    oadlist = tempbuf;
    num = *oadlist++;

    if ((num >= maxnum) || (num == 0))
    {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_OTHERS_ERROR;
    }

    capture_oad = buf_to_uint32_msb(p);
    p += 4;
    scheme = (uint8_t)((capture_oad >> 13) & 0x07); //方案号

    if ((0x5002 != OI) && (0 != scheme)) //除分钟冻结外 不支持多方案配置
    {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_OTHERS_ERROR;
    }

    for (i = 0; i < num; i++)
    {
        temp_oad = buf_to_uint32_msb(oadlist);
        if (capture_oad == temp_oad)
        {
            break;
        }
        oadlist += 4;
    }

    if (i >= num)
    {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_OTHERS_ERROR;
    }
    else
    {
        offset = scheme * 3;//对应周期
        period_buf[offset]--;
    
        memcpy(oadlist, oadlist + 4, CaptureLen + tempbuf - oadlist);//关联对象
        tempbuf[0] -= 1;
    
        // write  period
        nd_set_index_port(port, PeriodId, &period_buf[0], PeriodLen);
    
        // write  Capture
        nd_set_index_port(port, CaptureId, &tempbuf[0], CaptureLen);
        //修改关联对象后 清零处理
        ret = modify_capture_clr_pro(instance, oad);
        if (ret < 0)
        {
            *dar = DAR_OTHERS_ERROR;
            return -DAR_OTHERS_ERROR;
        }
    }

    return (int)(p - buf);
}

int freeze_delete_all_capture(void *instance, uint32_t oad, uint8_t* buf, uint8_t* dar)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t maxnum;//, scheme;//, offset;num, 
    uint8_t tempbuf[200], period_buf[3 * 8], depth_buf[1 + 2 * 15];
    uint8_t* p = buf;
//    uint8_t* oadlist = tempbuf;
    uint16_t OI, CaptureLen, PeriodLen, DepthLen;//period, depth,
    uint32_t CaptureId, PeriodId, DepthId;
//    uint32_t capture_oad;

    struct record_storage_id_info_t  record_id_info;
    int ret;

    if (*p++ != TYPE_null)
    {
        *dar = DAR_TYPE_NOT_MATCH;
        return -DAR_TYPE_NOT_MATCH;
    } 
    
    ret = get_record_id_info(instance, oad, &record_id_info);
    if (ret <= 0)
    {
        return -DAR_OBJECT_NOT_EXIST;
    }

    CaptureId = record_id_info.capture_index;
    PeriodId = record_id_info.period_index;
    DepthId = record_id_info.depth_index;
    CaptureLen = record_id_info.capture_len;
    PeriodLen = record_id_info.period_len;
    DepthLen = record_id_info.depth_len;
    maxnum = (CaptureLen - 1) / 4;

    OI = (uint16_t)(oad >> 16);

    memset(period_buf, 0, sizeof(period_buf));
    memset(depth_buf, 0, sizeof(depth_buf));
    memset(tempbuf, 0, sizeof(tempbuf));

    // write  period
    nd_set_index_port(port, PeriodId, &period_buf[0], PeriodLen);

    // write  Capture
    nd_set_index_port(port, CaptureId, &tempbuf[0], CaptureLen);

    // write  depth
    nd_set_index_port(port, DepthId, &depth_buf[0], DepthLen);


    //修改关联对象后 清零处理
    ret = modify_capture_clr_pro(instance, oad);
    if (ret < 0)
    {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_OTHERS_ERROR;
    }
    return (int)(p - buf);
}


int ACTION_5_Frozen(void *instance, uint32_t id, uint8_t* buf, void *ctx)
{  

    uint8_t* p = buf;
//    uint16_t i;
//    uint8_t tempbuf[200];
//    uint8_t* des = tempbuf;
    uint8_t  dar = 0;
//    int ret;

    if (!nd_mb_valid(instance))
    {
        return -DAR_OTHERS_ERROR;
    }

    uint16_t oi;
    uint8_t methond, index;

    oi = (uint16_t)((id & 0xFFFF0000) >> 16);
    methond = (uint8_t)((id & 0x0000FF00) >> 8);
    index = (uint8_t)(id & 0x000000FF);

    switch (methond)
    {
    case 3: // 触发一次冻结 
        if ((0x5000 != oi))
        {
            dar = DAR_OBJECT_UNDEF;
            return -DAR_OBJECT_UNDEF;
        }
        if ((p[0] != TYPE_long_unsigned))
        {
            dar = DAR_TYPE_NOT_MATCH;
            return -DAR_TYPE_NOT_MATCH;
        }
        p++;
        nd_mbase_trigger_insfreeze_delay_sec(nd_mb_mbase(instance)) = buf_to_uint16_msb(p);
        return (int)(p - buf);

    case 4: // 添加一个冻结关联对象属性 
        return freeze_add_capture(instance, id, p, &dar, 0);

    case 5: //  删除一个冻结关联对象属性 
        return freeze_delete_one_capture(instance, id, p, &dar);

    case 7: // 批量添加冻结对象属性 
        return freeze_add_capture(instance, id, p, &dar, 1);

    case 8: //  清除关联对象属性表 
        return freeze_delete_all_capture(instance, id, p, &dar);


    default:
        break;
    }

    return -DAR_OBJECT_UNDEF;
}
