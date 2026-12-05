#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/core/ports/platform.h"
#include "components/core/ports/resource_access.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "lib_ana.h"
#include "domains/telemetry/freeze/schedule.h"
#include "domains/telemetry/freeze/backfill.h"
#include "domains/telemetry/freeze/sequence.h"
#include "components/profiles/stategrid_single/include/app_config.h"
#include "components/profiles/stategrid_single/include/freeze_applications.h"
#include "components/storage/engine/freeze_layout.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/profiles/stategrid_single/include/freeze_data_port.h"

static const nd_freeze_data_port_t *freeze_data(void *instance)
{
    return ((stategrid_context_t *)instance)->freeze_data;
}

static void freeze_stored_datetime(const uint8_t* p, nd_datetime_t* out)
{
    out->second = p[0];
    out->minute = p[1];
    out->hour = p[2];
    out->day = p[3];
    out->month = (p[4] < 1) ? 1 : p[4];
    out->year = (uint16_t)(p[5] + 2000);
}

static void freeze_to_legacy_tm(const nd_datetime_t* in, struct tm* out)
{
    out->tm_sec = in->second;
    out->tm_min = in->minute;
    out->tm_hour = in->hour;
    out->tm_mday = in->day;
    out->tm_mon = in->month - 1;
    out->tm_year = in->year - 1900;
}

static void freeze_now_datetime(const struct tm* time, nd_datetime_t* out)
{
    out->second = time->tm_sec;
    out->minute = time->tm_min;
    out->hour = time->tm_hour;
    out->day = time->tm_mday;
    out->month = time->tm_mon + 1;
    out->year = (uint16_t)(time->tm_year + 1900);
}
//计算记录型配置关联对象时  总长度是否超预留空间，  入参关联对象、深度，  事件无深度，需传Null.
//并且计算保存分钟冻结8个方案中每个方案的空间大小偏移(扇区)
int nd_freeze_record_size_sectors(void *instance, nd_freeze_key_t key,
                                  uint8_t *capture_ptr, uint8_t *depth_ptr)
{
    void *port =
        stategrid_resource_port((stategrid_context_t *)instance);
    const nd_freeze_data_port_t *data = freeze_data(instance);
    nd_freeze_record_info_t info;
    uint16_t i;
    uint16_t sector_size[9] = {0};
    uint32_t sector = 0;
    uint32_t sector_max;
    uint8_t scheme_num;

    if (data == NULL || capture_ptr == NULL)
    {
        return -1;
    }
    if (data->record_info(instance, key, &info) < 0)
    {
        return -1;
    }

    scheme_num = (key.kind == ND_FREEZE_MINUTE) ? 8 : 1;
    sector_max = info.on_flash ? (info.area_bytes / 4096u) : info.area_bytes;

    for (i = 0; i < scheme_num; i++)
    {
        uint32_t offset = 0;
        uint32_t depth = info.default_depth;

        if (data->capture_bytes(instance, (uint8_t)i, capture_ptr, &offset) < 0)
        {
            return -1;
        }
        if (depth_ptr != NULL)
        {
            depth = buf_to_uint16_msb(&depth_ptr[2 * i]);
        }
        if (info.on_flash)
        {
            sector_size[i] = (uint16_t)sector;
        }
        if (depth != 0)
        {
            sector += nd_freeze_scheme_units(info.on_flash, offset, depth);
        }
    }
    sector_size[i] = (uint16_t)sector;

    if (sector <= sector_max)
    {
        if (key.kind == ND_FREEZE_MINUTE)
        {
            uint32_t addr = ((DEV_EEPROM << 24)
                             + (mbase_block_parameter << 16) + MinFrez_Sectors);
            nd_set_index_port(port, addr, (uint8_t *)&sector_size[0], 18);
        }
        return 1;
    }
    return -1;
}

//分冻结 各方案空间分配  恢复出厂参数时，分钟冻结必须调用 
int freez_size_sectors_init(void *instance, nd_freeze_key_t key)
{
    void *port =
        stategrid_resource_port((stategrid_context_t *)instance);
    const nd_freeze_data_port_t *data = freeze_data(instance);
    nd_freeze_record_info_t info;
    uint8_t tempbuf[200], depth[1 + 2 * 15];
    int ret;

    if (data == NULL || data->record_info(instance, key, &info) < 0)
    {
        return -1;
    }

    ret = nd_get_index_port(port, info.capture_index, &tempbuf[0],
                            sizeof(tempbuf));
    if (ret < 0)
    {
        return -1;
    }
    ret = nd_get_index_port(port, info.depth_index, &depth[0], sizeof(depth));
    if (ret < 0)
    {
        return -1;
    }

    ret = nd_freeze_record_size_sectors(instance, key, tempbuf, depth);
    if (ret < 0)
    {
        return -1;
    }
    return 1;
}


int instant_freeze_judge(void *instance, void *task, void *mesg)
{
    nd_freeze_instant_storage_t instant_storage;
    nd_freeze_instant_t *instant = nd_freeze_instant_of(&instant_storage);
    nd_freeze_instant_view_t instant_view = {0};

    nd_freeze_key_t key = { ND_FREEZE_INSTANT, 0 };


    if (nd_mbase_trigger_insfreeze_delay_sec(nd_mb_mbase(instance)) == 0xFFFF)
    {
        return -1;
    }

    instant_view.remaining = nd_mbase_trigger_insfreeze_delay_sec(nd_mb_mbase(instance));
    instant_view.armed = 1;
    nd_freeze_instant_set(instant, &instant_view);

    if (!nd_freeze_instant_step(instant))
    {
        nd_freeze_instant_get(instant, &instant_view);
        nd_mbase_trigger_insfreeze_delay_sec(nd_mb_mbase(instance)) = instant_view.remaining;
        return -1;
    }

    nd_mbase_trigger_insfreeze_delay_sec(nd_mb_mbase(instance)) = 0xFFFF;

    freeze_data(instance)->record_create(
        instance, key, &((stategrid_context_t *)instance)->time);


    //memcpy((uint8_t*)&record_time.tm_sec, (uint8_t*)(&((stategrid_context_t *)instance)->time).tm_sec, sizeof(struct tm));
    return 1;
}



int rollback_sequence(void *instance, nd_freeze_key_t key, uint16_t rollback_num)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);


    uint32_t sequence = 0, s_index = 0;
    nd_freeze_record_info_t info;
    struct circular_info_t circular_info = {0};
    uint16_t SeqId = 0;
    uint8_t tmpbuf[300];
    int ret;
    ret = freeze_data(instance)->record_info(instance, key, &info);
    if (ret < 0)
    {
        return -(255);
    }

    SeqId = (uint16_t)info.sequence_index;

    if ((SeqId >= MinuteFreeze1_seq) && (SeqId <= MinuteFreeze8_seq))
    {
        sequence = (nd_mbase_minute_freeze_seq(nd_mb_mbase(instance)))[SeqId - MinuteFreeze1_seq];
    }
    else
    {
        nd_get_index_port(port, info.sequence_index, (uint8_t*)&sequence, sizeof(sequence));
    }

    circular_info.start_mark = 0;
    circular_info.end_mark = 0xffffffffU;
    circular_info.mode =   0;
    ret = nd_log_output_port(port, info.save_index,  tmpbuf, 1, &circular_info);

    sequence = nd_freeze_sequence_rollback(sequence, rollback_num,
                                           (uint8_t)(circular_info.valid_num != 0));

    if ((SeqId >= MinuteFreeze1_seq) && (SeqId <= MinuteFreeze8_seq))
    {
        (nd_mbase_minute_freeze_seq(nd_mb_mbase(instance)))[SeqId - MinuteFreeze1_seq] = sequence;

        s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_persistent_eprom << 16) + \
        nd_mb_offset_minute_freeze_seq()) + ((SeqId - MinuteFreeze1_seq) * 4) -  nd_mb_offset_persistent_section_start();
        nd_set_offset_port(port, s_index, (uint8_t*)&(nd_mbase_minute_freeze_seq(nd_mb_mbase(instance)))[SeqId - MinuteFreeze1_seq], 4);
    }
    else
    {
        nd_set_index_port(port, info.sequence_index, (uint8_t*)&sequence, sizeof(sequence));
    }

    return 1;
}

#if 1
//设置或修改时间后调用  冻结回退处理
//finish_check: 5A - 检查是否有未完成的回滚操作。 
//              其他- 回滚操作
static const nd_freeze_key_t freeze_rollback_keys[11] = {
    { ND_FREEZE_MINUTE, 0 }, { ND_FREEZE_MINUTE, 1 },
    { ND_FREEZE_MINUTE, 2 }, { ND_FREEZE_MINUTE, 3 },
    { ND_FREEZE_MINUTE, 4 }, { ND_FREEZE_MINUTE, 5 },
    { ND_FREEZE_MINUTE, 6 }, { ND_FREEZE_MINUTE, 7 },
    { ND_FREEZE_HOUR, 0 }, { ND_FREEZE_DAY, 0 }, { ND_FREEZE_MONTH, 0 },
};

int record_rollback_after_set_time(void *instance, uint8_t finish_check)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);


    uint8_t i, num = 0, buffer[10] = { 0xFF };

    uint32_t addr,last_timesec, curr_timesec;
    uint16_t rollback_seq_num[11] = { 0 };
    int ret = 0;
    void *platform = instance;


    if (finish_check == 0x5A)
    {
        if (nd_mbase_record_rollback_flag(nd_mb_mbase(instance)) != 0x5A)
        {
            return 1;
        }
    }

    ret = freeze_data(instance)->time_change_markers(instance, &last_timesec,
                                                     &curr_timesec);
    if (ret < 0)
    {
        return -1;
    }

    if (nd_freeze_rollback_required(last_timesec, curr_timesec))
    {
        // 非检查 情况下 保存回退标志 
        if (finish_check != 0x5A)
        {
            nd_mbase_record_rollback_flag(nd_mb_mbase(instance)) = 0x5A;
            
            addr = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_persistent_eprom << 16) + \
            nd_mb_offset_record_rollback_flag()) -  nd_mb_offset_persistent_section_start();
            nd_set_offset_port(port, addr, (uint8_t*)&nd_mbase_record_rollback_flag(nd_mb_mbase(instance)), sizeof(nd_mbase_record_rollback_flag(nd_mb_mbase(instance))));
        }
        
        num = 0;
        for (i = 0; i < 11; i++)
        {
            nd_freeze_record_info_t info;

            //掉电退出
            if (ANA_GetStatus(ANA_STATUS_VDCINDROP))    
            {
                return 1;
            }
            nd_platform_watchdog_kick(platform);
            if (freeze_data(instance)->record_info(instance,
                                                   freeze_rollback_keys[i],
                                                   &info) < 0)
            {
                continue;
            }
            
            rollback_seq_num[i] = nd_log_append_rollback(instance,
                                                         info.save_index,
                                                         public_block_flash,
                                                         last_timesec,
                                                         curr_timesec);
            if (rollback_seq_num[i] > 0)
            {
                rollback_sequence(instance, freeze_rollback_keys[i],
                                  rollback_seq_num[i]);
                num++;
            }
        }

        if (i >= 11)
        {
            //清除回退标志
            nd_mbase_record_rollback_flag(nd_mb_mbase(instance)) = 0;
            
            addr = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_persistent_eprom << 16) + \
            nd_mb_offset_record_rollback_flag()) -  nd_mb_offset_persistent_section_start();
            nd_set_offset_port(port, addr, (uint8_t*)&nd_mbase_record_rollback_flag(nd_mb_mbase(instance)), sizeof(nd_mbase_record_rollback_flag(nd_mb_mbase(instance))));
        }
    }

    return 1;
}
#endif
int minute_freeze_judge(void *instance, void *task, void *mesg)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint8_t i, period[24];
    uint32_t index;
    nd_datetime_t now;
    uint16_t PeriodID = MinuteFreeze_period;
    nd_freeze_key_t key;

    if ((&((stategrid_context_t *)instance)->time)->tm_sec != 0)
    {
        return -1;
    }

    // 周期
    index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + PeriodID);
    nd_get_index_port(port, index, &period[0], sizeof(period));

    freeze_now_datetime((&((stategrid_context_t *)instance)->time), &now);

    for (i = 0; i < 8; i++)
    {
        nd_freeze_period_t freeze_period;

        freeze_period.valid = period[3 * i];
        freeze_period.interval = buf_to_uint16_msb(&period[3 * i + 1]);

        if (nd_freeze_period_due(&now, &freeze_period, 1))
        {
            key.kind = ND_FREEZE_MINUTE;
            key.scheme = i;
            freeze_data(instance)->record_create(instance, key, NULL);
        }
    }
    return 1;
}
int hour_freeze_judge(void *instance, void *task, void *mesg)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint8_t period[24];
    uint32_t index;
    nd_datetime_t now;
    nd_freeze_period_t freeze_period;
    uint16_t PeriodID = HourFreeze_period;
    nd_freeze_key_t key = { ND_FREEZE_HOUR, 0 };



    if (((&((stategrid_context_t *)instance)->time)->tm_sec != 0) || ((&((stategrid_context_t *)instance)->time)->tm_min != 0))
    {
        return -1;
    }
    // 周期
    index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + PeriodID);
    nd_get_index_port(port, index, &period[0], sizeof(period));

    freeze_now_datetime((&((stategrid_context_t *)instance)->time), &now);
    freeze_period.valid = period[0];
    freeze_period.interval = buf_to_uint16_msb(&period[1]);

    if (nd_freeze_period_due(&now, &freeze_period, 60))
    {
        freeze_data(instance)->record_create(instance, key, NULL);
    }

    return 1;
}

int day_freeze_judge(void *instance, void *task, void *mesg)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint8_t period[24]= {0}, tmp[10] = {0};
    uint32_t index;
    nd_datetime_t now;
    nd_freeze_period_t freeze_period;
    uint16_t PeriodID = DayFreeze_period;
    nd_freeze_key_t key = { ND_FREEZE_DAY, 0 };

    if (((&((stategrid_context_t *)instance)->time)->tm_sec != 0) || ((&((stategrid_context_t *)instance)->time)->tm_min != 0) || ((&((stategrid_context_t *)instance)->time)->tm_hour != 0))
    {
        return -1;
    }

    //读最近一次冻结时间 比较当前时间记录是否已存在   待添加
    //待添加

    // 周期
    index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + PeriodID);
    nd_get_index_port(port, index, &period[0], sizeof(period));

    freeze_now_datetime((&((stategrid_context_t *)instance)->time), &now);
    freeze_period.valid = period[0];
    freeze_period.interval = buf_to_uint16_msb(&period[1]);

    if (nd_freeze_period_due(&now, &freeze_period, 60*24))
    {
            //保存 结算时间
        tmp[0] = (&((stategrid_context_t *)instance)->time)->tm_sec ;
        tmp[1] = (&((stategrid_context_t *)instance)->time)->tm_min ;
        tmp[2] = (&((stategrid_context_t *)instance)->time)->tm_hour;
        tmp[3] = (&((stategrid_context_t *)instance)->time)->tm_mday;
        tmp[4] = (&((stategrid_context_t *)instance)->time)->tm_mon + 1;
        tmp[5] = (uint8_t)(((&((stategrid_context_t *)instance)->time)->tm_year + 1900)-2000);

        index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + LastDayFreezTime);
        nd_set_index_port(port, index, &tmp[0], 6);

        freeze_data(instance)->record_create(instance, key, NULL);
    }

    return 1;
}

//月冻结
int month_freeze_judge(void *instance, void *task, void *mesg)
{
    nd_datetime_t now;
    nd_freeze_key_t key = { ND_FREEZE_MONTH, 0 };

    freeze_now_datetime((&((stategrid_context_t *)instance)->time), &now);
    if (!nd_freeze_month_due(&now))
    {
        return -1;
    }

    //读最近一次冻结时间 比较当前时间记录是否已存在   待添加
    //待添加

    // 周期
    //void *port = stategrid_resource_port((stategrid_context_t *)instance);
    //index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + PeriodID);
    //nd_get_index_port(port, index, &period[0], sizeof(period));

    //if (1 == freeze_judge(instance, &period[0], 60 * 24, &record_time))
    {
        freeze_data(instance)->record_create(instance, key, NULL);
    }

    return 1;
}

#if 1


//上电日冻结补冻结处理
int day_freeze_power_on_pro(void *instance, void *task, void *mesg)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    
    uint8_t tmp[10];
    struct tm pd_tm;
    nd_datetime_t now_dt, pd_dt, last_dt;
    nd_datetime_t dates[ND_FREEZE_DAY_CATCH_UP_MAX];
    uint32_t s_index, tmp_u32;
    uint16_t    period;
    uint8_t count, i;
    int ret;
    void *platform = instance;

    //获取周期 天
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + DayFreeze_period);
    nd_get_index_port(port, s_index, &tmp[0], 3);
    
    period =  buf_to_uint16_msb(&tmp[1]);
    if (period == 0)
    {
        period = 1;
    }

    ndv_memcopy((uint8_t *)&pd_tm,(uint8_t *)(&nd_mbase_v_powerdown_tm(nd_mb_mbase(instance))), sizeof(nd_mbase_v_powerdown_tm(nd_mb_mbase(instance))));

    if (false == rtc_tm_valid(&nd_mbase_v_powerdown_tm(nd_mb_mbase(instance))))    // 模拟停电时间无效          取上次停电时间
    {
        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + PDTime_Frez); // 冻结停电时间
        ret = nd_get_index_port(port, s_index, (uint8_t *)&tmp_u32, 4);
        rtc_localtime(tmp_u32, &pd_tm);

        if ((ret < 0) || (tmp_u32 == 0) || (false == rtc_tm_valid(&pd_tm)))   // 冻结停电时间无效  则使用电表停电时间
        {
            if (false == rtc_tm_valid(&nd_mbase_powerdown_tm(nd_mb_mbase(instance))))   // 电表停电时间无效       退出
            {
                return 0;
            }
            ndv_memcopy((uint8_t *)&pd_tm,(uint8_t *)(&nd_mbase_powerdown_tm(nd_mb_mbase(instance))), sizeof(nd_mbase_powerdown_tm(nd_mb_mbase(instance))));
        }
    }

    freeze_now_datetime((&((stategrid_context_t *)instance)->time), &now_dt);
    freeze_now_datetime(&pd_tm, &pd_dt);

    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + LastDayFreezTime);
    nd_get_index_port(port, s_index, &tmp[0], 6);
    freeze_stored_datetime(tmp, &last_dt);

    count = nd_freeze_day_backfill(&now_dt, &pd_dt, &last_dt, period,
                                   dates, ND_FREEZE_DAY_CATCH_UP_MAX);

    for (i = 0; i < count; i++)
    {
        struct tm record_tm;

        freeze_to_legacy_tm(&dates[i], &record_tm);

        // 刷新最近一次时间
        tmp[0] = dates[i].second;
        tmp[1] = dates[i].minute;
        tmp[2] = dates[i].hour;
        tmp[3] = dates[i].day;
        tmp[4] = dates[i].month;
        tmp[5] = (uint8_t)(dates[i].year - 2000);

        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + LastDayFreezTime);
        nd_set_index_port(port, s_index, &tmp[0], 6);

        freeze_data(instance)->record_create(
            instance, (nd_freeze_key_t){ ND_FREEZE_DAY, 0 }, &record_tm);
        nd_platform_watchdog_kick(platform);
    }


    return 1;
}



//  上电补结算冻结处理           上电调用 
int bill_freeze_power_on_pro(void *instance, void *task, void *mesg)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    
    uint8_t tmp[10];
    struct tm pd_tm;
    nd_datetime_t now_dt, pd_dt, last_dt;
    nd_freeze_bill_date_t bill_dates[ND_FREEZE_BILL_DATES];
    nd_freeze_bill_event_t events[ND_FREEZE_BILL_DATES * ND_FREEZE_BILL_CATCH_UP_MONTHS];
    uint32_t s_index, tmp_u32;
    uint8_t count, i;
    int ret = 0;
    void *platform = instance;

    ndv_memcopy((uint8_t *)&pd_tm,(uint8_t *)(&nd_mbase_v_powerdown_tm(nd_mb_mbase(instance))), sizeof(nd_mbase_v_powerdown_tm(nd_mb_mbase(instance))));

    if (false == rtc_tm_valid(&nd_mbase_v_powerdown_tm(nd_mb_mbase(instance))))    // 模拟停电时间无效          取上次停电时间
    {
        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + PDTime_Frez); // 冻结停电时间
        ret = nd_get_index_port(port, s_index, (uint8_t *)&tmp_u32, 4);
        rtc_localtime(tmp_u32, &pd_tm);
        if ((ret < 0) || (tmp_u32 == 0)  || (false == rtc_tm_valid(&pd_tm)))   // 冻结停电时间无效  则使用电表停电时间
        {
            if (false == rtc_tm_valid(&nd_mbase_powerdown_tm(nd_mb_mbase(instance))))   // 电表停电时间无效       退出
            {
                return 0;
            }
            ndv_memcopy((uint8_t *)&pd_tm,(uint8_t *)(&nd_mbase_powerdown_tm(nd_mb_mbase(instance))), sizeof(nd_mbase_powerdown_tm(nd_mb_mbase(instance))));
        }
    }

    freeze_now_datetime((&((stategrid_context_t *)instance)->time), &now_dt);
    freeze_now_datetime(&pd_tm, &pd_dt);

    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + LastBillingTime);
    nd_get_index_port(port, s_index, &tmp[0], 6);
    freeze_stored_datetime(tmp, &last_dt);

    for(i=0;i<ND_FREEZE_BILL_DATES;i++)
    {
        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Balance_Time + i);
        nd_get_index_port(port, s_index, tmp, 2);
        bill_dates[i].day = tmp[0];
        bill_dates[i].hour = tmp[1];
    }

    count = nd_freeze_bill_backfill(&now_dt, &pd_dt, &last_dt, bill_dates, events,
                                    ND_FREEZE_BILL_DATES * ND_FREEZE_BILL_CATCH_UP_MONTHS);

    for (i = 0; i < count; i++)
    {
        struct tm record_tm;

        freeze_to_legacy_tm(&events[i].when, &record_tm);

        if (events[i].slot == 0)
        {
            nd_mbase_first_MbillDay_flag(nd_mb_mbase(instance)) = 0x5A;
        }

        // 刷新最近一次结算时间
        tmp[0] = events[i].when.second;
        tmp[1] = events[i].when.minute;
        tmp[2] = events[i].when.hour;
        tmp[3] = events[i].when.day;
        tmp[4] = events[i].when.month;
        tmp[5] = (uint8_t)(events[i].when.year - 2000);

        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + LastBillingTime);
        nd_set_index_port(port, s_index, &tmp[0], 6);

         // 记录1次结算       需根据i判断需量结算是否填空，
        // 第1结算日过后，最大需量清零                是否需要发送消息？             待添加
        freeze_data(instance)->record_create(
            instance, (nd_freeze_key_t){ ND_FREEZE_BILL, 0 }, &record_tm);
        nd_platform_watchdog_kick(platform);
    }

    return 0;
}

#endif

//结算冻结
int bill_freeze_judge(void *instance, void *task, void *mesg)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

        uint32_t s_index;
        nd_datetime_t now, last_bill;
        uint8_t tmp[20];
        uint8_t billdate[3][2];
        uint16_t LastBillTimeID = LastBillingTime;
        nd_freeze_key_t key = { ND_FREEZE_BILL, 0 };
        uint8_t  i;

        if (((&((stategrid_context_t *)instance)->time)->tm_sec != 0) || ((&((stategrid_context_t *)instance)->time)->tm_min != 0))
        {
            return -1;
        }

        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + LastBillTimeID);
        nd_get_index_port(port, s_index, &tmp[0], 6);

        last_bill.second = tmp[0];
        last_bill.minute = tmp[1];
        last_bill.hour = tmp[2];
        last_bill.day = tmp[3];
        last_bill.month = (tmp[4] < 1) ? 1 : tmp[4];
        last_bill.year = (uint16_t)(tmp[5] + 2000);

        for(i=0;i<3;i++)
        {
            s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Balance_Time + i);
            nd_get_index_port(port, s_index, tmp, 2);
            billdate[i][0] = tmp[0];
            billdate[i][1] = tmp[1];
        }

        freeze_now_datetime((&((stategrid_context_t *)instance)->time), &now);

        nd_mbase_first_MbillDay_flag(nd_mb_mbase(instance)) = 0;
        for (i = 0; i < 3; i++)
        {
            nd_freeze_bill_date_t bill;

            bill.day = billdate[i][0];
            bill.hour = billdate[i][1];

            if (!nd_freeze_bill_due(&now, &last_bill, &bill))
            {
                continue;
            }

            //第二、第三结算日时需量需要清成FF
            if (i == 0x00)
            {
                nd_mbase_first_MbillDay_flag(nd_mb_mbase(instance)) = 0x5A;
            }

            //保存 结算时间
            tmp[0] = now.second;
            tmp[1] = now.minute;
            tmp[2] = now.hour;
            tmp[3] = now.day;
            tmp[4] = now.month;
            tmp[5] = (uint8_t)(now.year - 2000);

            s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + LastBillTimeID);
            nd_set_index_port(port, s_index, &tmp[0], 6);

            freeze_data(instance)->record_create(instance, key, NULL);
            last_bill = now;
        }

        return false;

}



#if (FREEZ_TEST_OVERTURN)
uint8_t test_freeze = 0;
#endif
// 每秒调用
int freeze_pro(void *instance, void *task, void *mesg)
{
    
#if RESET_INFO    
        //复位记录测试代码
        if (*(&((stategrid_context_t *)instance)->reset_flag) == 0x5A)
        {
            
            send_event_mesg_pro(instance, NULL, StepCutFreeze, NULL, 1);
        }
#endif   



#if (FREEZ_TEST_OVERTURN)   
    if (test_freeze)
    {
    
        send_recordflag_mesg(instance, task,  MinuteFreeze1, NULL);
        send_recordflag_mesg(instance, task,  HourFreeze, NULL);
        send_recordflag_mesg(instance, task,  DayFreeze, NULL);          
        //send_recordflag_mesg(instance, task,  MonthFreeze, NULL);           
        //send_recordflag_mesg(instance, task,  BillFreeze, NULL);   
        
        //send_recordflag_mesg(instance, task,  SeasonTabCutFreeze, NULL);   
        //send_recordflag_mesg(instance, task,  DayTabCutFreeze, NULL);   
        //send_recordflag_mesg(instance, task,  InstantFreeze, NULL);   
    }
    else
#endif    
    {
    
        record_rollback_after_set_time(instance, 0x5A);//冻结回滚检查


#if(UPGRADE_MODE == UPGRADE_MODE_LOCAL)
        if (nd_mbase_frz_min_start_dlysec(nd_mb_mbase(instance)) == 0)
#endif
        {
            minute_freeze_judge(instance, task, mesg); //分钟冻结
        }   
        
        hour_freeze_judge(instance, task, mesg);   //小时冻结
        day_freeze_judge(instance, task, mesg);    //日冻结
        month_freeze_judge(instance, task, mesg);  //月冻结
        instant_freeze_judge(instance, task, mesg); //瞬时冻结
        bill_freeze_judge(instance, task, mesg);   //结算冻结

    }

    return 1;
}

int recover_minFreeze_sequence(void *instance)
{
    uint32_t sequence = 0;
    uint8_t i;

    for(i = 0; i < 8; i++)
    {    
        sequence = 0;
        if (freeze_data(instance)->last_sequence(instance, i, &sequence) == 0)
        {
            (nd_mbase_minute_freeze_seq(nd_mb_mbase(instance)))[i] =
                nd_freeze_sequence_recover((nd_mbase_minute_freeze_seq(nd_mb_mbase(instance)))[i], sequence);
        }
    }
    return 0;
}
// 上电调用
int freeze_power_on_pro(void *instance, void *task, void *mesg)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint32_t tmp_u32 = 0, s_index;
    
    nd_mbase_trigger_insfreeze_delay_sec(nd_mb_mbase(instance)) = 0xFFFF; 
    
    record_rollback_after_set_time(instance, 0x5A);

    if (*(&((stategrid_context_t *)instance)->reset_flag) == 0x5A)
    {
        recover_minFreeze_sequence(instance); //分钟冻结序号检查
    }

    day_freeze_power_on_pro(instance, task, mesg);
    bill_freeze_power_on_pro(instance, task, mesg);
    nd_mbase_frz_replenish_end(nd_mb_mbase(instance)) = 0x5A; //完成补冻结
    
    tmp_u32 = 0;
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + PDTime_Frez); // 清冻结停电时间
    nd_set_index_port(port, s_index, (uint8_t *)&tmp_u32, 4);
    
    memset((uint8_t *)(&nd_mbase_v_powerdown_tm(nd_mb_mbase(instance))), 0 , sizeof(nd_mbase_v_powerdown_tm(nd_mb_mbase(instance))));
    return 1;
}


