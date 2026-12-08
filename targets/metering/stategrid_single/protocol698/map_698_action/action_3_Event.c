#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "resource_ids.h"
#include "components/core/types/type_def.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_object_port.h"
#include "targets/metering/stategrid_single/protocol698/nd698_core.h"
#include "components/profiles/stategrid_single/object/nd_obj_meter_type.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "cpu_surport.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/freeze_applications.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "targets/metering/stategrid_single/protocol698/resource_map.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"
#include "components/core/utils/utils.h"
// 单个事件是否支持复位判断
int single_event_clear_judge(uint16_t oi)
{

    if ((0x3013 == oi) || (0x3014 == oi) || (0x3015 == oi))
    {
        return -1;
    }

    return 1;
}


//记录事件清零列表
int event_clear_omd_add(void *instance, uint32_t omd, uint16_t chn)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t tempbuf[7];
//    uint16_t id;
    uint32_t index;
    int ret;

    memset(tempbuf, 0, sizeof(tempbuf));

    tempbuf[0] = 0x01;
    tempbuf[1] = 0x01;
    tempbuf[2] = 0x53;
    uint32_to_buf_msb(omd, tempbuf + 3);


    index = ((RES_DEV_EEPROM << 24) + (mbase_block_parameter << 16) + EventClr_List);
    ret = nd_set_index_port(port, index, &tempbuf[0], 7);
    return ret;
}


int event_add_one_capture(void *instance, uint32_t oad , uint8_t *buf, uint8_t *dar)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint8_t* p = buf;
    uint16_t i;
    uint8_t tempbuf[200] = {0};
    uint16_t oi;
    uint8_t attr, index, Schem,  maxnum, num;
    struct record_storage_id_info_t info;
    uint8_t* oadlist = tempbuf;
    uint16_t CaptureLen;
    uint32_t CaptureId, capture_oad, temp_oad;
    uint8_t* apdu_cache = ((stategrid_context_t *)instance)->apdu_cache; 


    if (!nd_mb_valid(instance))
    {
        return -DAR_OTHERS_ERROR;
    }

    int ret = get_record_id_info(instance, oad, &info);
    if (ret < 0)
    {
        return -DAR_OBJECT_NOT_EXIST;
    }
    
    CaptureId = info.capture_index;
    CaptureLen = info.capture_len;// 
    maxnum = (CaptureLen - 1) / 4;

    oi = (uint16_t)((oad & 0xFFFF0000) >> 16);
    attr = (uint8_t)((oad & 0x00001F00) >> 8);
    index = (uint8_t)(oad & 0x000000FF);
    

    if ((*p++ != TYPE_OAD) || ( (oad & 0xF0000000) != 0x30000000))
    {
        *dar =  DAR_OTHERS_ERROR;
        return -DAR_TYPE_NOT_MATCH;
    }
    
    capture_oad = buf_to_uint32_msb(p);
    Schem = get_OAD_Schem(capture_oad);
    
    if ((oi == 0x3013) && ( nd_mbase_key_state(nd_mb_mbase(instance)) == false ))
    {
        *dar = DAR_RW_REJECT;
        return -DAR_RW_REJECT;
    }

    ret = nd_obj_oi_meter_type_valid(instance, get_OAD_OI(capture_oad));
    if(ret < 0){
        return -DAR_RW_REJECT;
    }

    ret = nd_size(instance, apdu_cache, ignore_OAD_Schem(capture_oad)); 
    if(ret < 0){
        return -DAR_RW_REJECT;
    }


#if 1 // vs 要求
    if ((Schem < 1) || (Schem > 4))
    {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_OTHERS_ERROR;
    }
#endif
    
    ret = nd_get_index_port(port, CaptureId, &tempbuf[0], sizeof(tempbuf));
    if (ret < 0)
    {
        tempbuf[0]=0;//*dar = DAR_OTHERS_ERROR;
        //return -DAR_OTHERS_ERROR;
    }
    oadlist = tempbuf;
    num = *oadlist++;

    if (num >= maxnum)
    {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_BUFFER_OVERFLOW;
    }
    
    for (i = 0; i < num; i++)
    {
        temp_oad = buf_to_uint32_msb(oadlist);
        oadlist += 4;
#if 1
        if (capture_oad == temp_oad)
        {
            //return (int)(p - buf);   //重复关联对象 返回成功
            //return DAR_SUCCESS;
            *dar = DAR_RW_REJECT;
            return -DAR_RW_REJECT; //重复关联对象 返回拒绝
            
        }
#endif        
    }
    memcpy(oadlist, p, 4);
    p += 4;

    tempbuf[0] = num + 1;

    ret = event_record_size_sectors(instance,tempbuf, oad);
    if (ret <= 0)
    {
        return -DAR_BUFFER_OVERFLOW;
    }

    ret = nd_set_index_port(port, CaptureId, &tempbuf[0], CaptureLen);
    if (ret < 0)
    {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_OTHERS_ERROR;
    }


    //修改关联对象后 清零处理
    ret = modify_capture_clr_pro(instance, oad);
    if (ret < 0)
    {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_OTHERS_ERROR;
    }

    stategrid_report_3320_list_confirmed_all_channel(instance, oad);
    
    return (int)(p - buf);
}

int event_delete_one_capture(void *instance, uint32_t oad, uint8_t *buf, uint8_t* dar)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t* p = buf;
    uint16_t i;
    uint8_t tempbuf[200] = { 0 };
    uint16_t oi;
    uint8_t attr, index, Schem, maxnum, num;
    struct record_storage_id_info_t info;
    uint8_t* oadlist = tempbuf;
    uint16_t CaptureLen;
    uint32_t CaptureId, capture_oad, temp_oad;

    if (!nd_mb_valid(instance))
    {
        return -DAR_OTHERS_ERROR;
    }

    int ret = get_record_id_info(instance, oad, &info);
    if (ret < 0)
    {
        return -DAR_OBJECT_NOT_EXIST;;
    }

    CaptureId = info.capture_index;
    CaptureLen = info.capture_len;// 
    maxnum = (CaptureLen - 1) / 4;

    oi = (uint16_t)((oad & 0xFFFF0000) >> 16);
    attr = (uint8_t)((oad & 0x00001F00) >> 8);
    index = (uint8_t)(oad & 0x000000FF);

    if ((*p++ != TYPE_OAD) || ((oad & 0xF0000000) != 0x30000000))
    {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_TYPE_NOT_MATCH;
    }
    capture_oad = buf_to_uint32_msb(p);
    
    ret = check_oad(capture_oad);
    if(ret < 0){
        return ret;
    }
    p += 4;
    Schem = get_OAD_Schem(capture_oad);

    if ((oi == 0x3013) && ( nd_mbase_key_state(nd_mb_mbase(instance)) == false ))
    {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_RW_REJECT;
    }



    ret = nd_get_index_port(port, CaptureId, &tempbuf[0], sizeof(tempbuf));
    if (ret < 0)
    {
        *dar = DAR_OTHERS_ERROR;
        return -DAR_OTHERS_ERROR;
    }

    oadlist = tempbuf;
    num = *oadlist++;

    if ((num > maxnum) || (num == 0))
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
        memcpy(oadlist, oadlist + 4, CaptureLen + tempbuf - oadlist);
        tempbuf[0] -= 1;

        ret = nd_set_index_port(port, CaptureId, &tempbuf[0], CaptureLen);
        if (ret < 0)
        {
            *dar = DAR_OTHERS_ERROR;
            return -DAR_OTHERS_ERROR;
        }


        //修改关联对象后 清零处理
        ret = modify_capture_clr_pro(instance, oad);
        if (ret < 0)
        {
            *dar = DAR_OTHERS_ERROR;
            return -DAR_OTHERS_ERROR;
        }

    }



    stategrid_report_3320_list_confirmed_all_channel(instance, oad);
    
    return (int)(p - buf);
}



int ACTION_3_Event(void *instance, uint32_t id, uint8_t* buf, nd_dl698_object_rsp_t *rsp)
{
    const nd_dl698_object_req_t* req = rsp->req;
    uint8_t* p = buf;
//    uint16_t i;
//    uint8_t tempbuf[200];
//    uint8_t* des = tempbuf;
    uint8_t  dar = 0;
    int ret;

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
    case 1: // 复位
        if (p[0] != TYPE_integer || p[1] != 0)
        {
            dar = DAR_OTHERS_ERROR;
            return -DAR_OTHERS_ERROR;
        }
        p += 2;
        if(nd_mbase_factor_mode(nd_mb_mbase(instance)) == false)
        {
            if((1 != req->time_tag_valid) || (req->time_tag[0] == 0))
            {
                return -DAR_TIME_TAG_INVALID;
            }
        }

        ret = single_event_clear_judge(oi);
    
        if (ret < 0)
        {
            dar = DAR_RW_REJECT;
            return -DAR_RW_REJECT;
        }

        if (oi == 0x3023)
        {
            //无功组合特征字特殊处理
        }
        event_clear_omd_add(instance, id, 0 /*req->channel */);
        
        //清零
        ret = clr_record(instance, id);
        if (ret < 0)
        {
            dar = DAR_OTHERS_ERROR;
            return -DAR_OBJECT_NOT_EXIST;
        }

        stategrid_report_3320_list_confirmed_all_channel(instance, id); //   77个 action  共 20秒  占用 17秒    测试 

        nd_mbase_flag_event_clear(nd_mb_mbase(instance)) = 0;
        record_event_no_mesg_pro(instance, NULL, EventClrS, NULL, 1);

        return (p - buf);

    case 4: //添加一个事件关联对象属性 
        return event_add_one_capture(instance, id, p,  &dar);

    case 5: //删除一个事件关联对象属性 
        return event_delete_one_capture(instance, id, p, &dar);

    default:
        break;
    }



    return -DAR_RW_REJECT;
}
