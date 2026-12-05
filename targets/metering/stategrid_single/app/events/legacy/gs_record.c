#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "port.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/message.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/core/ports/resource_access.h"
#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "domains/telemetry/events/record_message.h"
#include "components/profiles/stategrid_single/include/app_config.h"
#include "targets/metering/stategrid_single/app/app_entry.h"
#include "domains/telemetry/events/power_event.h"
#include "domains/telemetry/events/record_capture.h"
#include "targets/metering/stategrid_single/app/events/events_applications.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "targets/metering/stategrid_single/app/metering_energy_adapter.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/profiles/stategrid_single/include/event_data_port.h"

#include "components/profiles/stategrid_single/include/demand_adapter.h"
#include "components/core/utils/utils.h"


#if RESET_INFO   
__no_init uint32_t resetinfo_file;  //复位信息
__no_init uint32_t resetinfo_line;  //复位信息   扩展 OAD 0xFFFF02
#endif

uint8_t get_activeflag(void *instance, uint16_t RecordId)
{

    if ((nd_mbase_active_flag(nd_mb_mbase(instance)))[RecordId / 8] & (1 << (RecordId % 8)))
    {
        return true;
    }
    return false;

}
void set_activeflag(void *instance, uint16_t RecordId)
{

    (nd_mbase_active_flag(nd_mb_mbase(instance)))[RecordId / 8] |= (1 << (RecordId % 8));
}

void clr_activeflag(void *instance, uint16_t RecordId)
{

    (nd_mbase_active_flag(nd_mb_mbase(instance)))[RecordId / 8] &= ~(1 << (RecordId % 8));
}

//手动结束事件时 需要调用 清 事件延时
void clr_event_duration(void *instance, uint16_t RecordId)
{

    switch(RecordId)
    {
        case OverCurrentAS:
            nd_mbase_OverCurrentAS_duration(nd_mb_mbase(instance)) = 0;
            break;
        case PowerOffS:
            nd_mbase_PowerOffS_duration(nd_mb_mbase(instance)) = 0;
            break;
        case CoverOpenS:
            nd_mbase_CoverOpenS_duration(nd_mb_mbase(instance)) = 0;
            break;
        case SwitchErrS:
            nd_mbase_SwitchErrS_duration(nd_mb_mbase(instance)) = 0;
            break;
        case PowerAbnormalS:
            nd_mbase_PowerAbnormalS_duration(nd_mb_mbase(instance)) = 0;
            break;
        case EmuErrS:
            nd_mbase_EmuErrS_duration(nd_mb_mbase(instance)) = 0;
            break;
        case RTCErrS:
            nd_mbase_RTCErrS_duration(nd_mb_mbase(instance)) = 0;
            break;
        case ZeroLineErrS:
            nd_mbase_ZeroLineErrS_duration(nd_mb_mbase(instance)) = 0;
            break;
        default:
            break;

    }
   
}



void set_recordflag(void *instance, uint16_t RecordId)
{
    //struct mbase_control_block_t* ctrl_block = (struct mbase_control_block_t*)task->ctx;

    (nd_mbase_record_flag(nd_mb_mbase(instance)))[RecordId / 8] |= (1 << (RecordId % 8));
}

void clr_recordflag(void *instance, uint16_t RecordId)
{
    //struct mbase_control_block_t* ctrl_block = (struct mbase_control_block_t*)task->ctx;

    (nd_mbase_record_flag(nd_mb_mbase(instance)))[RecordId / 8] &= ~(1 << (RecordId % 8));
}









//记录接口
//发送记录标识
void send_recordflag_mesg(void *instance, void *task, uint16_t RecordId, uint8_t* payload)
{
    (void)task;
    (void)payload;
    set_recordflag(instance, RecordId);
    nd_record_message_send(instance, RecordId);
}

//事件记录接口-发消息
// mode 1：记录发生   0 不记录。 -1 记录结束
void send_event_mesg_pro(void *instance, void *task, uint16_t RecordId, uint8_t* payload, int mode)
{
    if (mode == 1) // 发生
    {
        send_recordflag_mesg(instance, task, RecordId, NULL);
    }
    else if (mode == -1) //结束
    {
        send_recordflag_mesg(instance, task, RecordId + 1, NULL);
    }
}


//事件记录接口-直接写存储
// mode 1：记录发生   0 不记录。 -1 记录结束
void record_event_no_mesg_pro(void *instance, void *task, uint16_t RecordId, uint8_t* payload, int mode)
{
    (void)task;
    (void)payload;

    if (mode == 1) // 发生
    {
        //set_activeflag(instance, RecordId); //外部处理
        set_recordflag(instance, RecordId);
        recv_record_process(instance, RecordId, NULL);


    }
    else if (mode == -1) //结束
    {
        //clr_activeflag(instance, RecordId);//外部处理
        set_recordflag(instance, RecordId + 1);
        recv_record_process(instance, RecordId + 1, NULL);
    }
}



void clr_sequence(void *instance, uint32_t sequence_index)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint32_t sequence = 0, s_index = 0;
    uint16_t SeqId = (uint16_t)sequence_index;


    if ((SeqId >= MinuteFreeze1_seq) && (SeqId <= MinuteFreeze8_seq))
    {
        (nd_mbase_minute_freeze_seq(nd_mb_mbase(instance)))[SeqId - MinuteFreeze1_seq] = 0;

        s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_persistent_eprom << 16) + \
        nd_mb_offset_minute_freeze_seq()) + ((SeqId - MinuteFreeze1_seq) * 4) -  nd_mb_offset_persistent_section_start();
        nd_set_offset_port(port, s_index, (uint8_t*)&(nd_mbase_minute_freeze_seq(nd_mb_mbase(instance)))[SeqId - MinuteFreeze1_seq], 4);
    }
    else
    {
        nd_set_index_port(port, sequence_index, (uint8_t*)&sequence, sizeof(sequence));
    }
}

//冻结或事件清零 接口    传入要清除的oad
static int clr_record_id(void *instance, uint16_t record_id)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint32_t s_index = 0;
    uint8_t i, tmpbuf[10] = {0};
    nd_event_clear_info_t info;
    int ret;

    if (instance == NULL || nd_event_clear_info(instance, record_id, &info) < 0)
    {
        return -1;
    }

    //清记录
    nd_log_clean_port(port, info.save_index);
    //清序号
    clr_sequence(instance, info.sequence_index);

    //累计时间清零
    if (info.acc_time)
    {
        *info.acc_time = 0;
    }

    clr_recordflag(instance, (uint16_t)info.save_index);
    //清事件标志
    if (info.event_class)
    {
        clr_activeflag(instance, (uint16_t)info.save_index);
        clr_event_duration(instance, (uint16_t)info.save_index);
    }

    switch(record_id)
    {
        case MeterWrS://编程记录
        {   //清编程列表
            MeterWr_obj_list_clear(instance, NULL, NULL);
        }
            break;
        case SwitchOffS: //电能表跳闸事件
        case SwitchOnS: //电能表合闸事件
        {   //2015 拉合闸成功 状态清除
            (void)nd_event_report_switch_cleared(instance, record_id);
        }
            break;
        case RTCErrS://时钟故障
        {
            //清最近一次广播导致时钟异常时间
            memset(tmpbuf, 0, sizeof(tmpbuf));
            s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + LastBroadcastTimeERR);
            nd_set_index_port(port, s_index, &tmpbuf[0], 3);
            nd_mbase_RTCErrS_status(nd_mb_mbase(instance)) = 0; //清时钟故障标志
        }
            break;
        case MeterWr645S://电能表编程事件645
        {   //清编程列表
            MeterWr645_obj_list_clear(instance, NULL, NULL);
        }
            break;
        case DayFreeze://日冻结
        {   //清最近一次日冻结时间
            clr_last_bill_time(instance, LastDayFreezTime);
        }
            break;
        case BillFreeze://结算冻结
        {   //清最近一次结算冻结时间
            clr_last_bill_time(instance, LastBillingTime);
        }
            break;

        default:
            break;
    }

    return 1;
}

int clr_record(void *instance, uint32_t oad)
{
    uint16_t record_id;

    if (instance == NULL || nd_event_record_id_from_oad(instance, oad, &record_id) < 0)
    {
        return -1;
    }
    return clr_record_id(instance, record_id);
}

//多个记录 清零    根据id列表
static int list_record_clr(void *instance, const uint16_t* id_list, uint16_t num)
{
    uint16_t i;
    int ret;

    for (i = 0; i < num; i++)
    {
        ret = clr_record_id(instance, id_list[i]);
        if (ret < 0)
        {
            return -1;
        }
    }
    return 1;
}


//多个记录 清零    除去事件清零事件和电表清零事件
static int list_record_clr_2(void *instance, const uint16_t* id_list, uint16_t num)
{
    uint16_t i;
    int ret;

    for (i = 0; i < num; i++)
    {
        if((id_list[i] == MeterClrS) || (id_list[i] == EventClrS))
        {
            continue;
        }
        ret = clr_record_id(instance, id_list[i]);
        if (ret < 0)
        {
            return -1;
        }
    }
    return 1;
}

//现存冻结记录列表
static const uint16_t freeze_clear_ids[] =
{
    MinuteFreeze1, MinuteFreeze2, MinuteFreeze3, MinuteFreeze4,
    MinuteFreeze5, MinuteFreeze6, MinuteFreeze7, MinuteFreeze8,
    HourFreeze, DayFreeze, BillFreeze, MonthFreeze,
    SeasonTabCutFreeze, DayTabCutFreeze, StepCutFreeze, InstantFreeze,
};

//停电结束或上电结束的事件   上电结束: uses_poweron = 1
static const struct
{
    uint16_t id;
    uint8_t uses_poweron;
} power_grid_close_ids[] =
{
    { OverCurrentAS, 0 },
    { SwitchErrS, 0 },
    { EmuErrS, 0 },
    { ZeroLineErrS, 0 },
    { PowerAbnormalS, 1 },
};

//现存事件列表
static const uint16_t event_clear_ids[] =
{
    OverCurrentAS, PowerOffS, MeterWrS, MeterClrS, EventClrS, SetTimeS,
    DayTabWrS, SeasonTabWrS, WeekTabWrS, BillDayWrS, CoverOpenS,
    SwitchOffS, SwitchOnS, HolidayWrS, ActCombWrS, SecretKeyWrS,
    SwitchErrS, PowerAbnormalS, RTCErrS, EmuErrS, BroadcastTimeS,
    ZeroLineErrS, MeterWr645S,
};

//事件清零 // 不包含事件清零事件 和电表清零事件
int event_clr(void *instance)
{
    int ret;

    ret = list_record_clr_2(instance, event_clear_ids,
                            (sizeof(event_clear_ids) / sizeof(event_clear_ids[0])));

    (void)nd_event_report_state_clear(instance);
    return ret;
}
//冻结清零
int freeze_clr(void *instance)
{
    int ret;

    ret = list_record_clr(instance, freeze_clear_ids,
                          (sizeof(freeze_clear_ids) / sizeof(freeze_clear_ids[0])));
    return ret;
}
// 电表清零
int meter_clr(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    const uint8_t tmpbuf[30] = {0};
    uint32_t s_addr = 0;
    stategrid_context_t *ctx = (stategrid_context_t *)instance;
    int saved = 1;

    nd_demand_adapter_clear(ctx->demand, rtc_mktime(&ctx->time));
    if (Demand_Save_data(instance) == 0)
    {
        saved = 0;
    }

    if (Energy_clr(instance) == 0)
    {
        saved = 0;
    }
    freeze_clr(instance); //冻结清零
    event_clr(instance);  // 事件清零
    clr_record_id(instance, EventClrS); //事件清零事件 清零
    clr_last_bill_time(instance, LastBillingTime);
    clr_last_bill_time(instance, LastDayFreezTime);
    if ((nd_mbase_factor_mode(nd_mb_mbase(instance)) == true)) //电表清零事件 清零
    {
        clr_record_id(instance, MeterClrS);

        s_addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Bat_UseTime);// 电池使用时间
        nd_set_index_port(port, s_addr, (uint8_t*)tmpbuf, 4);
    }

    //其他清零    待添加
    nd_mbase_disp_borrow(nd_mb_mbase(instance)) = 0;   //显示借位清零
    nd_mbase_sta(nd_mb_mbase(instance)) &= F_RemoteRelayOn;  //清除控制命令状态,保留保电状态
    nd_mbase_cmd_errstate(nd_mb_mbase(instance)) = 0;        //错误信息字
    mac_suspend_reset(instance);
    nd_mbase_password_err_cnt(nd_mb_mbase(instance)) = 0;     //密码锁清零
    nd_mbase_cmd_dostate(nd_mb_mbase(instance)) = 0;          //控制命令执行状态字清零
    nd_mbase_meterclear(nd_mb_mbase(instance)) = 0x5a;

#if RESET_INFO    
    resetinfo_file = 0;
    resetinfo_line = 0;
#endif        
    return saved;
}

//清月度用电量
int clr_MonthEC(void *instance)
{
    if (metering_energy_clear_month(
            metering_energy_ledger_from_instance(instance)) != 0)
    {
        return 0;
    }

    Save_EC2(instance, 1);

    return 1;
}

//清最近一次结算时间   //清最近一次日冻结时间 // LastBillingTime +  LastDayFreezTime
int clr_last_bill_time(void *instance, uint32_t ID)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint32_t s_index;
    uint8_t tmpbuf[10] = {0};
    
    memset(tmpbuf, 0, sizeof(tmpbuf));
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + ID);
    nd_set_index_port(port, s_index, &tmpbuf[0], 6);
    return 1;
}


//修改关联对象时 调用 清零
int modify_capture_clr_pro(void *instance, uint32_t oad)
{
    uint16_t record_id;
    uint8_t i, scheme;
    int ret = 0;

    if (instance == NULL || nd_event_record_id_from_oad(instance, oad, &record_id) < 0)
    {
        return -1;
    }

    if ((record_id >= MinuteFreeze1) && (record_id <= MinuteFreeze8))
    {
        scheme = (uint8_t)(record_id - MinuteFreeze1);
        for (i = 0; i < 8; i++)
        {
            ret = clr_record_id(instance, (uint16_t)(MinuteFreeze1 + (scheme | i)));
        }
    }
    else
    {
        ret = clr_record_id(instance, record_id);
    }
    return ret;
}

// 每秒调用
int event_pro(void *instance, void *pipeline, void *mesg)
{
      ia_over_event_judge(instance, pipeline, mesg);    // 电能表A相过流事件
      PowerOff_event_judge(instance, pipeline, mesg);   // 电能表掉电事件  
      SwitchErr_event_judge(instance, pipeline, mesg);  // 电能表负荷开关误动作事件
      ZeroLineErr_event_judge(instance, pipeline, mesg);// 零线电流异常事件 
      CoverOpen_event_judge(instance, pipeline, mesg);  // 电能表开盖事件  
      RTCErr_event_judge(instance, pipeline, mesg);     // 电能表时钟故障事件 
      EmuErr_event_judge(instance, pipeline, mesg);     // 电能表计量芯片故障事件


      (void)nd_event_report_poll(instance);

      return 1;

}

int event_poweroff_save(void *instance, void *pipeline, void *mesg)
{
    uint32_t s_index, s_len; 
    
    nd_mbase_pd_cover_EndRecord_flag(nd_mb_mbase(instance)) = 0;
    
    
    
    //void *port = stategrid_resource_port((stategrid_context_t *)instance);
    //s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) +
    //nd_mb_offset_active_flag());
    //nd_set_offset_port(port, s_index, (uint8_t*)&(nd_mbase_active_flag(nd_mb_mbase(instance)))[0], 100);

    //s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) +
    //nd_mb_offset_active_flag());
    //s_len = nd_mb_offset_v_powerdown_tm() - nd_mb_offset_active_flag();
    //nd_set_offset_port(port, s_index, (uint8_t*)&(nd_mbase_active_flag(nd_mb_mbase(instance)))[0], s_len);
    return 1;
}

//停电下每秒调用  主要处理事件累计时间
int event_LowPower_pro(void *instance, void *pipeline, void *mesg)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint32_t s_index;

    /*
    if(*(&((stategrid_context_t *)instance)->reset_flag) == 0x5A) //未上过电
    {
        return true;
    }
    */
    nd_mbase_pd_active_flag_update(nd_mb_mbase(instance)) = 0;

    PowerOff_LowPower_pro(instance, pipeline, mesg);
    PowerAbnormal_LowPower_pro(instance, pipeline, mesg);
    CoverOpen_event_LowPower_pro(instance, pipeline, mesg);

    if (nd_mbase_pd_active_flag_update(nd_mb_mbase(instance)) == 0x5A)
    {
        s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_persistent_eprom << 16) + 
                    (nd_mb_offset_active_flag() -  nd_mb_offset_persistent_section_start()) );
        nd_set_offset_port(port, s_index, (uint8_t*)&(nd_mbase_active_flag(nd_mb_mbase(instance)))[0], 50);
    }

    
    return true;
}


//上电处理
int event_PowerOn_pro(void *instance, void *pipeline, void *mesg)
{
    uint8_t payload[20] ={0}, tmp[15]={0};
    uint16_t i, RecordId;
    struct record_storage_id_info_t info;
    struct tm tmpTM;
    int ret;


    (void)nd_event_active_report_clear(instance);

    for (i = 0; i < (sizeof(power_grid_close_ids) / sizeof(power_grid_close_ids[0])); i++)
    {
        struct tm *when;

        if (nd_event_record_slot(instance, power_grid_close_ids[i].id,
                                              &info.save_index) < 0)
        {
            continue;
        }

        if (power_grid_close_ids[i].uses_poweron)
        {
            when = &((stategrid_context_t *)instance)->time;
        }
        else
        {
            when = &nd_mbase_powerdown_tm(nd_mb_mbase(instance));
        }

        RecordId = power_grid_close_ids[i].id;
        if (true == get_activeflag(instance, RecordId))
        {
            if (nd_event_close_payload(instance, when, payload,
                                                    sizeof(payload)) < 0)
            {
                continue;
            }
            clr_activeflag(instance, RecordId);
            clr_event_duration(instance, RecordId);
            recv_record_process(instance, RecordId + 1, payload);
        }
    }

    //上电结束电源异常事件
    

    //停电下的累计时间 保存。
    nd_event_power_resume_state_storage_t resume_storage;
    nd_event_power_resume_state_t *resume =
        nd_event_power_resume_state_of(&resume_storage);
    nd_event_power_resume_view_t resume_view = {
        .power_off_acc = nd_mbase_PowerOffS_acc_time(nd_mb_mbase(instance)),
        .power_off_low = nd_mbase_PowerOffS_time_low_power_cnt(nd_mb_mbase(instance)),
        .cover_open_acc = nd_mbase_CoverOpenS_acc_time(nd_mb_mbase(instance)),
        .cover_open_low = nd_mbase_CoverOpenS_time_low_power_cnt(nd_mb_mbase(instance)),
        .power_abnormal_acc = nd_mbase_PowerAbnormalS_acc_time(nd_mb_mbase(instance)),
        .power_abnormal_low = nd_mbase_PowerAbnormalS_time_low_power_cnt(nd_mb_mbase(instance)),
    };
    nd_event_power_resume_set(resume, &resume_view);

    nd_event_power_resume(resume);
    nd_event_power_resume_get(resume, &resume_view);
    nd_mbase_PowerOffS_acc_time(nd_mb_mbase(instance)) = resume_view.power_off_acc;
    nd_mbase_CoverOpenS_acc_time(nd_mb_mbase(instance)) = resume_view.cover_open_acc;
    nd_mbase_PowerAbnormalS_acc_time(nd_mb_mbase(instance)) = resume_view.power_abnormal_acc;
    nd_mbase_PowerOffS_time_low_power_cnt(nd_mb_mbase(instance)) = resume_view.power_off_low;
    nd_mbase_CoverOpenS_time_low_power_cnt(nd_mb_mbase(instance)) = resume_view.cover_open_low;
    nd_mbase_PowerAbnormalS_time_low_power_cnt(nd_mb_mbase(instance)) = resume_view.power_abnormal_low;

    
    return true;
}


enum scheme_mode
{
    FRZ_1 = 0,  //顺序固定
    FRZ_2,
    FRZ_3,
    FRZ_4,
    FRZ_5,
    FRZ_6,
    FRZ_7,
    FRZ_8,

    START_MODE = 10,
    END_MODE = 11,
};


//record_head 记录头 首字节为个数，后续为OAD，  
//mode 0-7 为冻结方案， 10为 事件发生 11位 结束
//capturelist  关联对象列表  首字节为个数，后续为OAD，
//mode 0-7 为冻结方案， 10为 事件发生 11为 结束
int read_record_capture(void *instance, uint8_t* databuf, uint32_t* CaptureList, enum scheme_mode mode, uint16_t* remain_size, uint16_t record_id, uint32_t save_index, uint8_t* payload)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint8_t* p;
    uint8_t i;
    struct circular_info_t circular_info = {0};
    int ret;

    p = databuf;
    if (CaptureList)
    {
        //read last1
        if(mode == END_MODE)  // 结束需要先获取上一次存储数据
        {
            ret = nd_log_output_port(port, save_index,  p, 1, &circular_info);
            if(ret < 0)
            {
                return -1;
            }
            
            if(circular_info.valid_num == 0)
            {
                return -1;
            }
            
            circular_info.curr_num = circular_info.valid_num - 1;//上1次

            ret = nd_log_output_port(port, save_index,  p, circular_info.unit_size, &circular_info);
            if(ret < 0)
            {
                return -1;
            }
        }
        
        for (i = 0; i < (CaptureList[0]); i++)
        {
            ret = nd_event_capture_value(instance, record_id, CaptureList[1 + i],
                                      (uint8_t)mode, payload, p, *remain_size);
            if (ret < 0)
            {
                return -1;
            }
            p += ret;
            *remain_size -= (uint16_t)ret;
        }
    }
    return (p - databuf);
}

//记录数据
//直接提供record_id  可不走消息 记录事件
int recv_record_process(void *instance, uint16_t record_id, uint8_t* payload)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint8_t mode = START_MODE;//enum scheme_mode mode = START_MODE;
    uint8_t data_buff[400] = { 0 };
    uint8_t *pdata = data_buff;
    uint16_t remain_size = (uint16_t)sizeof(data_buff);
    uint32_t CaptureList[50 + 1] = { 0 };
    uint32_t save_index = 0;
    int ret;
    uint8_t report_updata = 0;

    if (instance == NULL)
    {
        return 0;
    }
    if (nd_event_record_mode(instance, record_id, &mode) < 0)
    {
        return 0;
    }
    if (nd_event_record_slot(instance, record_id, &save_index) < 0)
    {
        return -1;
    }

    (void)nd_event_capture_list(instance, record_id, CaptureList, 50 + 1);

    //读取关联对象数据
    pdata += read_record_capture(instance, pdata, CaptureList, (enum scheme_mode)mode, &remain_size, record_id, save_index, payload);

    // 读取序号 ++
    if ((mode != END_MODE))  // 结束 不需要加序号
    {
        (void)nd_event_sequence_next(instance, record_id, (data_buff+1));
    }

    //调用ND_SET保存数据
    if (mode == END_MODE)
    {
        nd_log_append_revise_port(port, save_index, data_buff, 0, (pdata - data_buff));
    }
    else
    {
        nd_log_append_port(port, save_index, data_buff, (pdata - data_buff));
    }


    if((mode == START_MODE) || (mode == END_MODE))  //事件类 
    {
        if ((record_id != MeterWrR) && (record_id != MeterWr645S) && (record_id != MeterWr645R)) //自扩
        {
            report_updata = 1;
        }
    }
    
    //上报列表 新增
    if(report_updata)                
    {
        (void)nd_event_report_committed(instance, record_id);
    }
    //结算日
    if(BillFreeze == record_id)
    {
        if(nd_mbase_first_MbillDay_flag(nd_mb_mbase(instance)) == 0x5A)
        {
            clr_MonthEC(instance);
            nd_mbase_first_MbillDay_flag(nd_mb_mbase(instance)) = 0;
        }
    }

    clr_recordflag(instance, record_id);
    return 1;

}

int sync_data_event(void *instance, uint16_t record_id)
{
    uint8_t payload[100]={0};

    recv_record_process(instance, record_id, payload);

    return 0;//返回0代表结束
}

