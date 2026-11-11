#include <stdbool.h>
#include "application/adapters/dl698/fr_report_frames.h"

#include "fr_698_env.h"
#include "parameter_port.h"
#include "report_list.h"
#include "meter_base_view.h"
#include "domain/common/status.h"
#include "domain/report/report_policy.h"
#include "domain/report/report_retry.h"

int active_report_3011_pro(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg, uint8_t eventtype)
{
    uint8_t data_buf[500]={0};
    uint8_t *ptr_cache, *ptr = data_buf;//nd_fr698_apdu_cache(instance);    // 500字节
    uint8_t* tmp_buff = nd_fr698_apdu_cache(instance) + 500; //保证300字节空间
    uint32_t rcsd_list[(REQ_RCSD_MAXNUM + 1)];
    uint32_t oad;
    uint8_t i;
    uint16_t  data_len = 0;
    uint8_t* esam_apdu_p;
    
    struct rsd_info_t rsd_info;
    int ret;

    if (false == active_report_enable_check(instance, pipeline, mesg))
    {
        return 0;
    }
    
    if (false == report_channel_check(instance, FR_698_CHL_PLC)) 
    {
        return 0;
    }

    if (false == active_report_check_3011(instance, pipeline, mesg, tmp_buff, eventtype)) 
    {
        return 0;
    }

    if (eventtype)
    {
        ptr_cache = ptr + 3;
    }
    else
    {
        ptr_cache = ptr;
    }

    esam_apdu_p = ptr_cache;
    *ptr_cache++ = 0x88;
    *ptr_cache++ = 0x02;
    *ptr_cache++ = nd_mb_report_piid(instance) & 0x3F;
    *ptr_cache++ = 0x01;

    oad = 0x30110201;
    ptr_cache += uint32_to_buf_msb(oad, ptr_cache); //oad

    oad = 0x30110200;
    get_capture_list(instance, oad, rcsd_list, 3);

    *ptr_cache++ = rcsd_list[0]; // rcsd个数
    if (rcsd_list[0] > REQ_RCSD_MAXNUM)
    {
        return -1;
    }

    for (i = 0; i < rcsd_list[0]; i++)
    {
        *ptr_cache++ = 0; // rcsd:oad
        ptr_cache += uint32_to_buf_msb(rcsd_list[1 + i], ptr_cache);
    }

    *ptr_cache++ = 1; // 数据


    memset((uint8_t *)&rsd_info, 0, sizeof(rsd_info));
    rsd_info.select = 9;
    rsd_info.last_no = 1;
    rsd_info.start_mark = 0;
    rsd_info.end_mark = 0xffffffffU;
    rsd_info.mode = 0;

    ret = record_data_package(instance, oad, tmp_buff, &rsd_info, rcsd_list,  300,  NULL);
    if (ret < 0)
    {
        return 0;
    }
    data_len = ret;
    ndv_memcopy(ptr_cache, tmp_buff, data_len);
    ptr_cache += data_len;

    *ptr_cache++ = 0; //跟随上报
    *ptr_cache++ = 0; //timeTag
    
    if (eventtype)
    {
        data_len = ptr_cache - ptr - 3;
        ptr[0] = 0x10;
        ptr[1] = 0x00;
        ptr[2] = data_len;   

        *ptr_cache++ = 0x02;//RN+MAC
        *ptr_cache++ = 0x0c;//RN长度

        if (nd_mb_esam_chip_abnormal(instance) == ND_EVENT_SET)
        {
            data_len = 12 + 5;
            memset(ptr_cache, 0xFF, data_len);
            *(ptr_cache + 12) = 0x04;
        }
        else
        {
            get_upreport_esam_rn_mac(instance, esam_apdu_p, data_len , ptr_cache);
            
            data_len = 12 + 5;
            ndv_move_buffer(ptr_cache+12, ptr_cache+13, 4);
            *(ptr_cache+12) = 0x04;       
        }
        ndv_memcopy(nd_mb_report_random_data(instance), ptr_cache, 12);
        ptr_cache += data_len;
    }

    
    ndv_memcopy(nd_fr698_apdu_cache(instance), data_buf, (ptr_cache - ptr));
    return (ptr_cache - ptr);

}

//获取模块通道 3320上报列表中主动上报 oad
//函数返回值为主动上报oad个数，    传入buf空间需保证300字节 
uint8_t active_report_3320list_get(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg, uint8_t* buf)
{
    nd_report_list_t list;
    uint8_t tmp_buf[241];
    uint8_t i, count = 0, rptmode;
    uint8_t *p = buf;

    if (dl698_parameter_read(DL698_PARAM_REPORT_3320_LIST_PLC, tmp_buf,
                             sizeof(tmp_buf)) != 0)
    {
        return 0;
    }
    if (nd_report_list_parse(&list, tmp_buf, sizeof(tmp_buf)) != 0)
    {
        return 0;
    }

    for (i = 0; i < list.count; i++)
    {
        rptmode = read_event_report_flag_mode(instance, list.oad[i], 1);
        if ((rptmode == FOLLOW_RPT) || (list.oad[i] == 0x30110200))
        {
            continue;
        }

        *p++ = TYPE_OAD;
        mem_swap_cpy(p, &tmp_buf[1 + (size_t)i * 4], 4);
        p += 4;
        count++;
    }
    return count;
}
//2015跟随上报状态字  检查是否需要上报，及获取状态字
//mode: 0 主动上报， 1跟随上报
uint32_t report_2015_get(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg, uint16_t chn, enum report_mode_t mode)
{
    uint32_t value;

    uint8_t rptmode = 0;

    rptmode = read_event_report_flag_mode(instance, 0x20150200, 1);

    if (rptmode != mode)//上报方式为跟随上报，才能跟随上报
    {
        return 0;
    }

    value = nd_mb_report_2015_state(instance)[chn%4];  //FR_698_CHL_PLC

    return value;
}
// 常规的3320和2015 主动上报组帧(apdu)
// get_data:0 只判断是否需要上报。  其他:获取一次上报内容
int active_report_normal_pro(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg, uint8_t get_data, nd_report_retry_t* retry)
{
    uint8_t* p, * apdu, num, flag, count = 0;
    uint32_t value = 0;
    uint16_t encry_len = 0, len_apdu = 0;
    int include_3320 = 0, include_2015 = 0;


    uint8_t data_buf[500]={0};
    uint8_t *ptr = data_buf; //nd_fr698_apdu_cache(instance);    // 500字节
    uint8_t* tmp_buff = nd_fr698_apdu_cache(instance) + 500; //保证300字节空间

    if (false == active_report_enable_check(instance, pipeline, mesg))
    {
        return 0;
    }

    if (false == report_channel_check(instance, FR_698_CHL_PLC))
    {
        return 0;
    }


    p = ptr;
    num = 0;
    flag = 0;

    if (retry->cmdtype & ND_REPORT_CMD_3320)
    {
        count = active_report_3320list_get(instance, pipeline, mesg, &tmp_buff[0]);
    }
    if (retry->cmdtype & ND_REPORT_CMD_2015)
    {
        value = report_2015_get(instance, pipeline, mesg, FR_698_CHL_PLC, ACTIVE_RPT);
    }

    nd_report_retry_normal_prepare(retry, get_data, count != 0, value != 0,
                                   &include_3320, &include_2015);

    if (!include_3320 && !include_2015)
    {
        return 0;
    }

    if (include_3320)
    {
        flag |= 0x01;
        num++;
    }
    if (include_2015)
    {
        flag |= 0x02;
        num++;
    }

    if (num == 0)
    {
        return 0;
    }
    *p++ = 0x10;
    *p++ = 0x00;
    *p++ = len_apdu;
    apdu = p;
    *p++ = 0x88;
    *p++ = 0x01;
    *p++ = nd_mb_report_piid(instance) & 0x3F;
    *p++ = num;

    if (flag & 0x01)
    {
        *p++ = 0x33;
        *p++ = 0x20;
        *p++ = 0x02;
        *p++ = 0x00;
        *p++ = 0x01;
        *p++ = TYPE_array;
        *p++ = count;
        ndv_memcopy(p, &tmp_buff[0], 5ul * count);
        p += 5ul * count;
    }

    if (flag & 0x02)
    {
        *p++ = 0x20;
        *p++ = 0x15;
        *p++ = 0x02;
        *p++ = 0x00;
        *p++ = 1;
        *p++ = TYPE_bit_string;
        *p++ = 0x20;
        p += uint32_to_buf_msb(value, p);
    }
    *p++ = 0;
    *p++ = 0;
    len_apdu = p - apdu;
    *(apdu - 1) = len_apdu;
    *p++ = 0x02;//RN+MAC
    *p++ = 0x0c;//RN长度

    if (nd_mb_esam_chip_abnormal(instance) == ND_EVENT_SET)
    {
        encry_len = 12 + 5;
        memset(p, 0xFF, encry_len);
        *(p + 12) = 0x04;
    }
    else
    {
        get_upreport_esam_rn_mac(instance, apdu, len_apdu , p);
        encry_len = 12 + 5;
        ndv_move_buffer(p+12, p+13, 4);
        *(p+12) = 0x04;       
    }
    ndv_memcopy(nd_mb_report_random_data(instance), p, 12); //拷贝随机数
    p += encry_len;

    ndv_memcopy(nd_fr698_apdu_cache(instance), data_buf, (len_apdu + encry_len + 5));
    
    return (len_apdu + encry_len + 5);
}

