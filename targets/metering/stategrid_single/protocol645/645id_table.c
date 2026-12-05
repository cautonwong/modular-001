#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "domains/power_control/tariff/tariff.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "645id_table.h"
#include "port.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "cpu_surport.h"
#include "components/profiles/stategrid_single/include/tariff_applications.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "infra/soc/v85xxp/v8500/v85xxp_system.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "components/profiles/stategrid_single/protocol698/factory_cfg.h"
#include "targets/metering/stategrid_single/protocol698/nd698_core.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

typedef uint8_t (*data_check_fun)(void *instance, uint32_t addr, uint8_t *, uint8_t *);


int dl645_table_get(uint32_t id, uintptr_t *addr, uint16_t *format,
                     uint32_t *info)
{
    return nd_sg645_lookup(id, addr, format, info);
}


static uint8_t dl645rd_date(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    uint8_t temp=0;
    
    *databuf++ = BYTE_BCD((uint8_t)(&((stategrid_context_t *)instance)->time)->tm_wday);
    *databuf++ = BYTE_BCD((uint8_t)(&((stategrid_context_t *)instance)->time)->tm_mday);
    *databuf++ = BYTE_BCD((uint8_t)(&((stategrid_context_t *)instance)->time)->tm_mon + 1);
    temp = (&((stategrid_context_t *)instance)->time)->tm_year + 1900 - 2000;
    *databuf++ = BYTE_BCD((uint8_t)temp);
    
    return 0;
}

static uint8_t dl645rd_time(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    *databuf++ = BYTE_BCD((uint8_t)(&((stategrid_context_t *)instance)->time)->tm_sec);
    *databuf++ = BYTE_BCD((uint8_t)(&((stategrid_context_t *)instance)->time)->tm_min);
    *databuf++ = BYTE_BCD((uint8_t)(&((stategrid_context_t *)instance)->time)->tm_hour);
    return 0;
}

static uint8_t dl645rd_datetime(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    uint8_t temp=0;
    *databuf++ = BYTE_BCD((uint8_t)(&((stategrid_context_t *)instance)->time)->tm_sec);
    *databuf++ = BYTE_BCD((uint8_t)(&((stategrid_context_t *)instance)->time)->tm_min);
    *databuf++ = BYTE_BCD((uint8_t)(&((stategrid_context_t *)instance)->time)->tm_hour);
    *databuf++ = BYTE_BCD((uint8_t)(&((stategrid_context_t *)instance)->time)->tm_wday);
    *databuf++ = BYTE_BCD((uint8_t)(&((stategrid_context_t *)instance)->time)->tm_mday);
    *databuf++ = BYTE_BCD((uint8_t)(&((stategrid_context_t *)instance)->time)->tm_mon + 1);
    temp = (&((stategrid_context_t *)instance)->time)->tm_year + 1900 - 2000;
    *databuf++ = BYTE_BCD((uint8_t)temp);
    return 0;
}

static uint8_t dl645rd_chgtime(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t addr1=0;
    uint16_t temp=0;
    uint8_t buf[7] = {0,};
    
    addr1 = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
    nd_get_index_port(port, addr1, buf, 7);
    
    *databuf++ = BYTE_BCD(buf[5]);  
    *databuf++ = BYTE_BCD(buf[4]);
    *databuf++ = BYTE_BCD(buf[3]);
    *databuf++ = BYTE_BCD(buf[2]);
    mem_swap_cpy((uint8_t *)&temp, buf, 2);
    if(temp >= 2000)
        temp = temp - 2000;
    *databuf++ = BYTE_BCD((uint8_t)temp);
    
    return 0;
}

static uint8_t dl645rd_meteraddr(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    
    memcpy(databuf, (nd_mbase_tsa(nd_mb_mbase(instance))), 6);
    
    return 0;
}

static uint8_t dl645rd_hex_bcd(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t addr1=0;
    uint32_t temp=0;
    uint8_t buf[4] = {0,},len=0, storage_len = 0;
    
    if((addr == ImaxProtectValue) || (addr == Meter_CT) || (addr == Meter_PT) 
       || (addr == IrAuthenTime) || (addr == Meter_Const1))    //拉闸电流门限需要从4字节转成3字节
    {
        len = 4;
        storage_len = 4;
    }
    else if((addr == (SeasonDay_Para+4)))    //协议2字节 存储1字节
    {
        len = 2;
        storage_len = 1;
    }
    else
    {
        len = *length;
        storage_len = len;
    }
    
    addr1 = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
    nd_get_index_port(port, addr1, buf, storage_len);
    mem_swap_cpy((uint8_t*)&temp, buf, storage_len);
    
    if(addr == ImaxProtectValue)
    {
        temp = temp/10;
    }
    HEX_BCD(databuf,temp);
    
    return 0;
}

static uint8_t dl645rd_meterno(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    mem_swap_cpy(databuf, (nd_mbase_meterNo(nd_mb_mbase(instance))), 6);
    return 0;
}

const uint8_t baud645[8] = {0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80};
const uint8_t baud698[8] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x06, 0x07, 0x00};
static uint8_t dl645rd_ram(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t id=0,StAddr=0, s_index = 0;
    uint8_t i=0,j,index=0, Baut = 0;
    uint16_t sate=0,sate1=0;
    
    memcpy((uint8_t *)&id, databuf-4, 4);
    switch(id)
    {
        case 0x04000301:    //轮显屏数
            *databuf = BYTE_BCD(nd_mbase_lcd_autodis_list_num(nd_mb_mbase(instance)));
            break;
        case 0x04000302:    //轮显每屏时间
            WORD_BCD2(databuf, nd_mbase_lcd_autodis_keep_sec(nd_mb_mbase(instance)));
            break;
        case 0x04000303:    //电能小数位数
            *databuf = BYTE_BCD(nd_mbase_energy_point(nd_mb_mbase(instance)));
            break;
        case 0x04000304:    //功率小数尾数
            *databuf = BYTE_BCD(nd_mbase_power_point(nd_mb_mbase(instance)));
            break;
        case 0x04000305:    //按显屏数
            *databuf = BYTE_BCD(nd_mbase_lcd_keydis_list_num(nd_mb_mbase(instance)));
            break;
        case 0x04000308:    //全显时间
            *databuf = BYTE_BCD(nd_mbase_lcd_poweron_all_dis_time(nd_mb_mbase(instance)));
            break;
        case 0x04000501:
        case 0x04000502:
        case 0x04000503:
        case 0x04000504:
        case 0x04000505:
        case 0x04000506:
        case 0x04000507:
        case 0x040005FF:
            index = id & 0x000000FF;
            if(index != 0xFF)
            {
                mem_swap_cpy((uint8_t*)&sate, (uint8_t*)&(nd_mbase_run_state(nd_mb_mbase(instance)))[index], 2);
                for(i=0; i<16; i++)
                {
                    sate1 = sate1 >> 1;
                    if(sate & 0x8000)
                    {
                        sate1 |= 0x8000;
                    }
                    sate = sate << 1;
                    
                }
                memcpy(databuf, (uint8_t*)&sate1, 2);
            }
            else
            {
                for(j=1;j<8;j++)
                {
                    mem_swap_cpy((uint8_t*)&sate, (uint8_t*)&(nd_mbase_run_state(nd_mb_mbase(instance)))[j], 2);
                    sate1 = 0;
                    for(i=0; i<16; i++)
                    {
                        sate1 = sate1 >> 1;
                        if(sate & 0x8000)
                        {
                            sate1 |= 0x8000;
                        }
                        sate = sate << 1;
                        
                    }
                    memcpy(databuf+2*(j-1), (uint8_t*)&sate1, 2);
                }
            }
            break;

        case 0x04001104:  //主动上报模式字
            ndv_memcopy(databuf, (nd_mbase_report_mode_645(nd_mb_mbase(instance))), 8);
            break;
        case 0x04100901:    //按键显示每屏时间
            WORD_BCD2(databuf, nd_mbase_lcd_keydis_keep_sec(nd_mb_mbase(instance)));
            break;
        case 0x04000705:    //载波波特率 
            Baut = get_current_plc_baud(instance);
            for(i=0;i<8;i++)
            {
                if(Baut == baud698[i])
                {
                    *databuf = baud645[i];
                    return 0;
                }
            }
            *databuf = 0x80;
            break;
        case 0x04000703:    //485波特率
            for(i=0;i<8;i++)
            {
                if(nd_mbase_Baut_rs485(nd_mb_mbase(instance)) == baud698[i])
                {
                    *databuf = baud645[i];
                    return 0;
                }
            }
            *databuf = 0x80;
            break;
        case 0x04000701:    //红外波特率
            *databuf = 0x04;
            break;
        case 0x04090801:    //过流事件阈值
            sate = nd_mbase_OverCurrent_threshold(nd_mb_mbase(instance))/1000;
            WORD_BCD2(databuf, sate);
            break;
        case 0x04090802:    //过流事件阈值
            *databuf = BYTE_BCD(nd_mbase_OverCurrent_duration_para(nd_mb_mbase(instance)));
            break;
        case 0xA8000100:    //工厂模式
            *databuf = nd_mbase_factor_mode(nd_mb_mbase(instance));
            if(nd_mbase_factor_mode(nd_mb_mbase(instance)) == true)
            {
                *databuf = 0xAA;
            }
            else 
            {
                *databuf = 0x00;
            }
            break;
        case 0xA8F00003:    //多功能配置字+
            memset(databuf, 0, 2);
            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + Meter_Type);
            nd_get_index_port(port, addr, (uint8_t*)databuf, 2); //区分判断 是否已经设置过表型
            //memcpy(databuf, (uint8_t *)&nd_mbase_metertype(nd_mb_mbase(instance)), 2);
            break;
        case 0xA8F00002:    //背光配置字
            memset(databuf, 0, 4);
            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Blt_Alarm_Byte);
            nd_get_index_port(port, addr, (uint8_t*)databuf, 4); 
            //memcpy(databuf, (uint8_t *)&nd_mbase_blt_alarm(nd_mb_mbase(instance)), 2);
            break;
        case 0xA8F00051://掉电主动上报的阈值时间(秒)hex  0x0E10
            memcpy(databuf, (uint8_t*)&nd_mbase_active_report_sec_limit(nd_mb_mbase(instance)), 2 );        
            break; 
        case 0xA8F00052://工频防潜开关
            *databuf = nd_mbase_no_filt(nd_mb_mbase(instance));
            break;
        case 0xA8F00055:    //电能定量保存阈值格式hex--0.01kwh
            memcpy(databuf, (uint8_t *)&nd_mbase_EC_SaveDiff(nd_mb_mbase(instance)), 2);
            break;  
        case 0xA601100F:
			StAddr = SoftwareCHK();
			memcpy( databuf, (unsigned char*)&StAddr, 4 );
			break;
    }
    return 0;
}

static uint8_t dl645rd_loction(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t addr1=0;
    uint8_t buf[10] = {0,};
    
    addr1 = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Meter_Location1);
    nd_get_index_port(port, addr1, buf, 10);
    *databuf++ = buf[9];
    *databuf++ = buf[7];
    *databuf++ = buf[5];
    *databuf++ = buf[3];
    
    addr1 = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Meter_Location2);
    nd_get_index_port(port, addr1, buf, 10);
    *databuf++ = buf[9];
    *databuf++ = buf[7];
    *databuf++ = buf[5];
    *databuf++ = buf[3];
    
    addr1 = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Meter_Location3);
    nd_get_index_port(port, addr1, buf, 5);
    *databuf++ = buf[4];
    *databuf++ = buf[3];
    *databuf++ = buf[2];
    
    return 0;
}

static uint8_t dl645rd_blanceday(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t addr1=0;
    uint8_t buf[2] = {0,};
    
    addr1 = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
    nd_get_index_port(port, addr1, buf, 2);
    *databuf++ = BYTE_BCD(buf[1]);
    *databuf++ = BYTE_BCD(buf[0]);
    return 0;
}

static uint8_t dl645rd_runbyte(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t s_index = 0;
 
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
    nd_get_index_port(port, s_index, databuf, 1);
    
    if(nd_mbase_relay_ctl_mode(nd_mb_mbase(instance)) == 0)   //（0：脉冲式，1：保持式）
        *databuf |= 0x01;
    else if(nd_mbase_relay_ctl_mode(nd_mb_mbase(instance)) == 1)
        *databuf &= ~0x01;

    if((nd_mbase_metertype(nd_mb_mbase(instance)) & F_ExternRelay_En) == 0) //内置 固定为0
    {
        *databuf &= ~0x01;
    }

    
    if(nd_mbase_lcd_12_mean(nd_mb_mbase(instance)) == 1)  // 0显示当前套、备用套时段; 1显示当前套、备用套费率
        *databuf |= 0x02;
    else
        *databuf &= ~0x02;
    
    return 0;
}

static uint8_t dl645rd_hex_string(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t i=0,word=0;
    uint32_t addr1 = 0;
    
    switch(addr)
    {
        case Measure_Mode:  //组合特征字
            word = nd_mbase_active_energy_cal_word(nd_mb_mbase(instance));
            break;
        case Weekend:  //周休日特征字
            addr1 = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
            nd_get_index_port(port, addr1, (uint8_t*)&word, 1);
            break;
    }
    *databuf = 0;
    for(i=0; i<8; i++)
    {
        if(word & 0x80)
        {
            *databuf |= 0x01<<i;
        }
        word = word << 1;
    }
    return 0;
}

static uint8_t dl645rd_meterchip(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    uint8_t len=0;
    
    len = rn8209c_get(instance, (uint8_t*)&addr, databuf);
    *length = len;
    return 0;
}

static uint8_t dl645rd_report_stat(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{

    report_state_read_pro(instance, databuf, length);
    
    return 0;
}



static uint8_t dl645wt_date(void *instance, uint32_t addr, uint8_t *prx, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t day = 0, settimebuf[4]={0,};
    uint8_t buffer[10]={0},temp[10]={0};
    uint32_t s_index = 0;

    //保存校时前时间 
    rtc_get_from_tm(instance,temp);
    mem_swap_cpy( &buffer[0], &temp[0], 7);
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + BeforSetT_Time);
    nd_set_index_port(port, s_index, buffer, 7);

    day = (&((stategrid_context_t *)instance)->time)->tm_mday;
    prx++;
    settimebuf[0] = *prx++;//日
    settimebuf[1] = *prx++;//月
    settimebuf[2] = *prx++;//年
    settimebuf[3] = GetWeek645(&settimebuf[0]);
    write_mcu_rtc_date(0, settimebuf, 4);
    read_mcu_rtc(0x00, (&((stategrid_context_t *)instance)->time));

    //保存校时后时间 
    rtc_get_from_tm(instance,temp);
    mem_swap_cpy( &buffer[0], &temp[0], 7);
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + AfterSetT_Time);
    nd_set_index_port(port, s_index, buffer, 7);
    
    if(day != (&((stategrid_context_t *)instance)->time)->tm_mday)  //跨日，清除广播校时标志位
    {
        nd_mbase_boardadjtime(nd_mb_mbase(instance)) = 0;
    }

    record_event_no_mesg_pro(instance, NULL, SetTimeS, NULL, 1);// 校时记录
    after_Time_set_hook(instance);
    
    return 0;
}

static uint8_t dl645wt_time(void *instance, uint32_t addr, uint8_t *prx, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t settimebuf[3]={0,};
    uint8_t buffer[10]={0},temp[10]={0};
    uint32_t s_index = 0;

    //保存校时前时间 
    rtc_get_from_tm(instance,temp);
    mem_swap_cpy( &buffer[0], &temp[0], 7);
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + BeforSetT_Time);
    nd_set_index_port(port, s_index, buffer, 7);
    
    settimebuf[0] = *prx++;//日
    settimebuf[1] = *prx++;//月
    settimebuf[2] = *prx++;//年
    write_mcu_rtc_time(0, settimebuf, 3);
    read_mcu_rtc(0x00, (&((stategrid_context_t *)instance)->time));

    //保存校时后时间 
    rtc_get_from_tm(instance,temp);
    mem_swap_cpy( &buffer[0], &temp[0], 7);
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + AfterSetT_Time);
    nd_set_index_port(port, s_index, buffer, 7);


    record_event_no_mesg_pro(instance, NULL, SetTimeS, NULL, 1);// 校时记录
    after_Time_set_hook(instance);

    return 0;
}

static uint8_t dl645wt_datetime(void *instance, uint32_t addr, uint8_t *prx, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t day = 0, settimebuf[7]={0,};
    uint8_t buffer[10]={0},temp[10]={0};
    uint32_t s_index = 0;

    //保存校时前时间 
    rtc_get_from_tm(instance,temp);
    mem_swap_cpy( &buffer[0], &temp[0], 7);
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + BeforSetT_Time);
    nd_set_index_port(port, s_index, buffer, 7);
    
    day = (&((stategrid_context_t *)instance)->time)->tm_mday;
    settimebuf[0] = *prx++;//秒
    settimebuf[1] = *prx++;//分
    settimebuf[2] = *prx++;//时
    prx++;//跳过周
    settimebuf[3] = *prx++;//日
    settimebuf[4] = *prx++;//月
    settimebuf[5] = *prx++;//年
    settimebuf[6] = GetWeek645(&settimebuf[3]);
    write_mcu_rtc(0, settimebuf, 7);
    read_mcu_rtc(0x00, (&((stategrid_context_t *)instance)->time));
    if(day != (&((stategrid_context_t *)instance)->time)->tm_mday)  //跨日，清除广播校时标志位
    {
        nd_mbase_boardadjtime(nd_mb_mbase(instance)) = 0;
    }

    //保存校时后时间 
    rtc_get_from_tm(instance,temp);
    mem_swap_cpy( &buffer[0], &temp[0], 7);
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + AfterSetT_Time);
    nd_set_index_port(port, s_index, buffer, 7);


    record_event_no_mesg_pro(instance, NULL, SetTimeS, NULL, 1);// 校时记录
    after_Time_set_hook(instance);

    
    return 0;
}

static uint8_t dl645wt_chgtime(void *instance, uint32_t addr, uint8_t *prx, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t addr1=0;
    uint16_t year=0;
    uint8_t buf[7] = {0,};
    
    buf[6] = 0xFF;  
    buf[5] = BCD_BYTE(*prx++);  //分
    buf[4] = BCD_BYTE(*prx++);  //时
    buf[3] = BCD_BYTE(*prx++);  //日
    buf[2] = BCD_BYTE(*prx++);  //月
    year = BCD_BYTE(*prx++) + 2000;  //年
    mem_swap_cpy((uint8_t*)&buf[0], (uint8_t*)&year, 2);//

    addr1 = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
    nd_set_index_port(port, addr1, buf, 7);
    
    return 0;
}

static uint8_t dl645wt_meteraddr(void *instance, uint32_t addr, uint8_t *prx, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t s_index=0;
    
    memcpy((nd_mbase_tsa(nd_mb_mbase(instance))), prx, 6);
    
    s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
            nd_mb_offset_tsa());
    nd_set_offset_port(port, s_index, (nd_mbase_tsa(nd_mb_mbase(instance))), 6); 
    
    return 0;
}

static uint8_t dl645wt_hex_bcd(void *instance, uint32_t addr, uint8_t *prx, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint32_t addr1=0;
    uint32_t temp=0,data=0;
    uint8_t buf[4] = {0,},len=0, storage_len = 0;
    uint16_t temp_u16 = 0;
    
    memcpy((uint8_t*)&temp, prx, *length);
    
    if((addr == ImaxProtectValue) || (addr == Meter_CT) || (addr == Meter_PT) 
       || (addr == IrAuthenTime) || (addr == Meter_Const1))    //拉闸电流门限需要从4字节转成3字节
    {
        len = 4;
        storage_len = 4;
    }
    else if((addr == (SeasonDay_Para+4)))    //协议2字节 存储1字节
    {
        len = 2;
        storage_len = 1;
    }

    else
    {
        len = *length;
        storage_len = len;
    }

    switch(len)
    {
        case 0x01:
            data = BCD_BYTE(temp);
            break;
        case 0x02:
            data = word_bcd_to_hex(temp);
            break;
        case 0x03:
        case 0x04:
            data = long_bcd_tohex(temp);
            break;
    }
    if(addr == ImaxProtectValue)
    {
        data = data*10;
    }
    mem_swap_cpy((uint8_t*)&temp, (uint8_t*)&data, storage_len);
    
    addr1 = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
    nd_set_index_port(port, addr1, (uint8_t*)&temp, storage_len);



    //同步更新ram

    switch(addr)
    {
        case ImaxProtectTime://大电流延时时间赋值
            mem_swap_cpy((uint8_t *)&nd_mbase_Prot_time(nd_mb_mbase(instance)), (uint8_t*)&temp, 2);
            if(nd_mbase_imaxmin(nd_mb_mbase(instance)) > 0)   //过流中修改时间，刷新
                nd_mbase_imaxmin(nd_mb_mbase(instance)) = nd_mbase_Prot_time(nd_mb_mbase(instance))*60;

            break;
            
        case ImaxProtectValue: 
            mem_swap_cpy((uint8_t*)&nd_mbase_I_Prot(nd_mb_mbase(instance)), (uint8_t*)&temp, 4);
            break;
        
        case Remote_RelayOffTime: 
            mem_swap_cpy((uint8_t *)&temp_u16, (uint8_t*)&temp, 2);
            if(nd_mbase_alarmmin(nd_mb_mbase(instance)) > 0)   //延时中刷新
            {
                nd_mbase_alarmmin(nd_mb_mbase(instance)) = temp_u16*60;   
            }
            break;
            
        default:
            break;
    }

    
    return 0;
}

static uint8_t dl645wt_ram(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    
    uint32_t id=0,s_index=0,dt=0;
    uint16_t temp=0;
    
    memcpy((uint8_t *)&id, databuf-12, 4);
    
    switch(id)
    {
        case 0x04000301:    //轮显屏数
            nd_mbase_lcd_autodis_list_num(nd_mb_mbase(instance)) = BCD_BYTE(*databuf);
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_lcd_autodis_list_num());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_lcd_autodis_list_num(nd_mb_mbase(instance)), 1);
            break;
        case 0x04000302:    //轮显每屏时间
            memcpy((uint8_t*)&temp, databuf, 2);
            nd_mbase_lcd_autodis_keep_sec(nd_mb_mbase(instance)) = word_bcd_to_hex(temp);
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_lcd_autodis_keep_sec());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_lcd_autodis_keep_sec(nd_mb_mbase(instance)), 2);
            break;
        case 0x04000303:    //电能小数位数
            nd_mbase_energy_point(nd_mb_mbase(instance)) = BCD_BYTE(*databuf);
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_energy_point());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_energy_point(nd_mb_mbase(instance)), 1);
            break;
        case 0x04000304:    //功率小数尾数
            nd_mbase_power_point(nd_mb_mbase(instance)) = BCD_BYTE(*databuf);
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_power_point());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_power_point(nd_mb_mbase(instance)), 1);
            break;
        case 0x04000305:    //按显屏数
            nd_mbase_lcd_keydis_list_num(nd_mb_mbase(instance)) = BCD_BYTE(*databuf);
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_lcd_keydis_list_num());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_lcd_keydis_list_num(nd_mb_mbase(instance)), 1);
            break;
        case 0x04000308:    //全显时间
            nd_mbase_lcd_poweron_all_dis_time(nd_mb_mbase(instance)) = BCD_BYTE(*databuf);
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_lcd_poweron_all_dis_time());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_lcd_poweron_all_dis_time(nd_mb_mbase(instance)), 1);
            break;
        case 0x04000701:    //紅外波特率設置無效
            break;
        case 0x04000705:    //plc波特率
            switch( *databuf )
            {
                case 0x02:  //600
                    nd_mbase_Baut_plc(nd_mb_mbase(instance)) = 1;
                    break;
                case 0x04:  //1200
                    nd_mbase_Baut_plc(nd_mb_mbase(instance)) = 2;
                    break;
                case 0x08:  //2400
                    nd_mbase_Baut_plc(nd_mb_mbase(instance)) = 3;
                    break;
                case 0x10:  //4800
                    nd_mbase_Baut_plc(nd_mb_mbase(instance)) = 4;
                    break;
                case 0x20:  //9600
                    nd_mbase_Baut_plc(nd_mb_mbase(instance)) = 6;
                    break;
                case 0x40:  //19200
                    nd_mbase_Baut_plc(nd_mb_mbase(instance)) = 7;
                    break;
            }
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_baut_plc());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_Baut_plc(nd_mb_mbase(instance)), 1);
            nd_mbase_baud_chg(nd_mb_mbase(instance)) = 0x02;  //更新串口波特率  
            break;
        case 0x04000703:    //485波特率
            switch( *databuf )
            {
                case 0x02:  //600
                    nd_mbase_Baut_rs485(nd_mb_mbase(instance)) = 1;
                    break;
                case 0x04:  //1200
                    nd_mbase_Baut_rs485(nd_mb_mbase(instance)) = 2;
                    break;
                case 0x08:  //2400
                    nd_mbase_Baut_rs485(nd_mb_mbase(instance)) = 3;
                    break;
                case 0x10:  //4800
                    nd_mbase_Baut_rs485(nd_mb_mbase(instance)) = 4;
                    break;
                case 0x20:  //9600
                    nd_mbase_Baut_rs485(nd_mb_mbase(instance)) = 6;
                    break;
                case 0x40:  //19200
                    nd_mbase_Baut_rs485(nd_mb_mbase(instance)) = 7;
                    break;
            }
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_baut_rs485());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_Baut_rs485(nd_mb_mbase(instance)), 1);
            nd_mbase_baud_chg(nd_mb_mbase(instance)) = 0x01;  //更新串口波特率
            break;
        case 0x04001104:  //主动上报模式字
            ndv_memcopy((nd_mbase_report_mode_645(nd_mb_mbase(instance))), databuf, 8);
            //保存 645上报模式字
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
            nd_mb_offset_report_mode_645());
            nd_set_offset_port(port, s_index, (uint8_t*)(nd_mbase_report_mode_645(nd_mb_mbase(instance))), 8);

            report_mode_set_from_645(instance, databuf);
            break;
        case 0x04090801:    //过流事件阈值
            memcpy((uint8_t*)&dt, databuf, 2);
            temp = word_bcd_to_hex(dt);
            nd_mbase_OverCurrent_threshold(nd_mb_mbase(instance)) = temp*1000;
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_over_current_threshold());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_OverCurrent_threshold(nd_mb_mbase(instance)), 4);
            break;
        case 0x04090802:    //过流事件阈值
            nd_mbase_OverCurrent_duration_para(nd_mb_mbase(instance)) = BCD_BYTE(*databuf);
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_over_current_duration_para());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_OverCurrent_duration_para(nd_mb_mbase(instance)), 1);
            break;
            
        case 0x04100901:    //按键显示每屏时间
            memcpy((uint8_t*)&temp, databuf, 2);
            nd_mbase_lcd_keydis_keep_sec(nd_mb_mbase(instance)) = word_bcd_to_hex(temp);
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_lcd_keydis_keep_sec());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_lcd_keydis_keep_sec(nd_mb_mbase(instance)), 2);
            break;
        case 0xA8F00002:    //背光报警配置字
            memcpy((uint8_t*)&nd_mbase_blt_alarm(nd_mb_mbase(instance)), databuf, 4);

            s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Blt_Alarm_Byte);
            nd_set_index_port(port, s_index, (uint8_t*)&nd_mbase_blt_alarm(nd_mb_mbase(instance)), 4);
            break;
        case 0xA8F00003:    //多功能配置字
            memcpy((uint8_t*)&nd_mbase_metertype(nd_mb_mbase(instance)), databuf, 2);
            s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + Meter_Type);
            nd_set_index_port(port, s_index, (uint8_t*)&nd_mbase_metertype(nd_mb_mbase(instance)), 2);
            break;
        case 0xA8F00051://掉电主动上报的阈值时间(秒)hex  0x0E10
            memcpy(&nd_mbase_active_report_sec_limit(nd_mb_mbase(instance)), databuf, 2);                
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_active_report_sec_limit());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_active_report_sec_limit(nd_mb_mbase(instance)), 2);//存储至EE  
            break;  
        case 0xA8F00052://工频防潜开关
            nd_mbase_no_filt(nd_mb_mbase(instance)) = *databuf;
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_no_filt());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_no_filt(nd_mb_mbase(instance)), 1);//存储至EE  
            break;
        case 0xA8F00055: //电能定量保存阈值hex       --0.01kwh  
            memcpy((uint8_t*)&nd_mbase_EC_SaveDiff(nd_mb_mbase(instance)), databuf, 2);
            s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + EC_SaveDiff_E);
            nd_set_index_port(port, s_index, (uint8_t*)&nd_mbase_EC_SaveDiff(nd_mb_mbase(instance)), 2);
            break;  
    }
    return 0;
}

static uint8_t dl645wt_loction(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t s_index = 0;
  
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Meter_Location1);
    nd_set_index_port(port, s_index, databuf, 10); 
    
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Meter_Location2);
    nd_set_index_port(port, s_index, databuf, 10);   
    
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Meter_Location3);
    nd_set_index_port(port, s_index, databuf, 5);

    return 0;
}

static uint8_t dl645wt_blanceday(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint32_t addr1=0;
    uint8_t buf[2] = {0};
    uint8_t buftmp[30] = {0};
    uint32_t s_index = 0;

    //-保存编程前
    nd_sg698_read_oad(instance, 0x41160200, buftmp, 20);
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + BeforSet_Balance);
    nd_set_index_port(port, s_index, buftmp, 20);
    buftmp[0] = buftmp[5]; // 第一结算日 
    buftmp[1] = buftmp[7];

    buf[1] = BCD_BYTE(*databuf++);
    buf[0] = BCD_BYTE(*databuf++);
    addr1 = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
    nd_set_index_port(port, addr1, buf, 2);


    if( addr == Balance_Time )
    {
        if ( (buf[0] != buftmp[0]) || (buf[1] != buftmp[1]) ) //第一结算日改变
        {
            nd_mbase_first_MbillDay_flag(nd_mb_mbase(instance)) = 0x5A;
            record_event_no_mesg_pro(instance, NULL, BillFreeze, NULL, 1);//
        }
    }

    record_event_no_mesg_pro(instance, NULL, BillDayWrS, NULL, 1);//

    return 0;
}

static uint8_t dl645wt_runbyte(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t s_index =0;
    
    if(*databuf & 0x01)
        nd_mbase_relay_ctl_mode(nd_mb_mbase(instance)) = 0;   //（0：脉冲式，1：保持式）
    else
        nd_mbase_relay_ctl_mode(nd_mb_mbase(instance)) = 1;

    s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
    nd_mb_offset_relay_ctl_mode());
    nd_set_offset_port(port, s_index, &nd_mbase_relay_ctl_mode(nd_mb_mbase(instance)), sizeof(nd_mbase_relay_ctl_mode(nd_mb_mbase(instance))));  

    
    if(*databuf & 0x02) 
        nd_mbase_lcd_12_mean(nd_mb_mbase(instance)) = 1;  // 0显示当前套、备用套时段; 1显示当前套、备用套费率
    else
        nd_mbase_lcd_12_mean(nd_mb_mbase(instance)) = 0;

    s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
    nd_mb_offset_lcd_12_mean());
    nd_set_offset_port(port, s_index, &nd_mbase_lcd_12_mean(nd_mb_mbase(instance)), sizeof(nd_mbase_lcd_12_mean(nd_mb_mbase(instance))));  

   
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
    nd_set_index_port(port, s_index, databuf, 1);
    
    return 0;
}

static uint8_t dl645wt_hex_string(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t i=0,word=0;
    uint32_t s_index = 0;
    uint8_t tmpbuf[30] = {0};
    
    for(i=0; i<8; i++)
    {
        if(*databuf & 0x80)
        {
            word |= 0x01<<i;
        }
        *databuf = *databuf << 1;
    }
    
    switch(addr)
    {
        case Measure_Mode:  //组合特征字
            //保存编程前
            nd_sg698_read_oad(instance, 0x41120200, tmpbuf, 3);
            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + BeforSet_ActCom);
            nd_set_index_port(port, addr, tmpbuf, 3);

            nd_mbase_active_energy_cal_word(nd_mb_mbase(instance)) = word;
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_active_energy_cal_word());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_active_energy_cal_word(nd_mb_mbase(instance)), 1);

            record_event_no_mesg_pro(instance, NULL, ActCombWrS, NULL, 1);// 
            break;
        case Weekend:  //周休日特征字
            s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
            nd_set_index_port(port, s_index, (uint8_t*)&word, 1);
            break;
    }
    return 0;
}

static uint8_t dl645wt_daytable(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t s_index;
    uint8_t i,temp[42]={0,};
    
    if((addr == Season_Table0) || (addr == Season_Table1))
    {
        for(i=0; i<14; i++)
        {
            temp[2] = BCD_BYTE(*databuf++);
            temp[1] = BCD_BYTE(*databuf++);
            temp[0] = BCD_BYTE(*databuf++);
            s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr + i);
            nd_set_index_port(port, s_index, temp, 3);
        }
    }
    else
    {
        for(i=0; i<14; i++)
        {
            temp[i*3+2] = BCD_BYTE(*databuf++);
            temp[i*3+1] = BCD_BYTE(*databuf++);
            temp[i*3+0] = BCD_BYTE(*databuf++);
        }
        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
        nd_set_index_port(port, s_index, temp, 3*ND_TARIFF_MAX_PERIODS);
    }
    return 0;
}
 
static uint8_t dl645wt_meterchip(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    int len;
    len = rn8209c_set(instance, databuf);
     *length = (uint8_t)len;
    return 0;
}


static uint8_t dl645wt_reset_report_state(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    uint8_t cnt, index;
        
    if (0 == nd_mbase_report_stat_already_read645(nd_mb_mbase(instance)))
    {
        return RS_ERR_OTHERS;
    }

    for (cnt = 0; cnt < 12; cnt++)
    {      
        for (index = 0; index < 8; index++) /*若复位状态字中包含已发生未读事件，返回异常应答，状态位保留*/
        {   
            if ((0 == (databuf[cnt] & (0x01 << index))) && (0 == ((nd_mbase_report_stat_read_cache645(nd_mb_mbase(instance)))[cnt] & (0x01 << index)))
                && ((nd_mbase_report_stat_645(nd_mb_mbase(instance)))[cnt] & (0x01 << index)))
            {
                return RS_ERR_OTHERS;
            }  

            if ((0 == (databuf[cnt] & (0x01 << index))) && ((nd_mbase_report_stat_read_cache645(nd_mb_mbase(instance)))[cnt] & (0x01 << index)))
            {
                (nd_mbase_report_stat_645(nd_mb_mbase(instance)))[12 + 8*cnt + index] = 0; 
                report_645stat_reset_from_645(instance, 8*cnt + index);
            }
        }

        (nd_mbase_report_stat_645(nd_mb_mbase(instance)))[cnt] &= databuf[cnt];
        (nd_mbase_report_stat_read_cache645(nd_mb_mbase(instance)))[cnt] &= databuf[cnt];
    }

    report_645stat_save(instance);        

    nd_mbase_report_stat_already_read645(nd_mb_mbase(instance)) = 0; 

    event_out_check(instance);

    return 0;	
}


static const CODE data_check_fun data_645read_table[] =
{
    0x00,                   //FORMAT_00
    dl645rd_date,           //FORMAT_01
    dl645rd_time,           //FORMAT_02
    dl645rd_datetime,       //FORMAT_03
    dl645rd_chgtime,        //FORMAT_04
    dl645rd_meteraddr,      //FORMAT_05
    dl645rd_hex_bcd,        //FORMAT_06
    dl645rd_meterno,        //FORMAT_07
    dl645rd_ram,            //FORMAT_08
    dl645rd_loction,        //FORMAT_09
    dl645rd_blanceday,      //FORMAT_0A
    dl645rd_runbyte,        //FORMAT_0B
    dl645rd_hex_string,     //FORMAT_0C
    0x00,                   //FORMAT_0D 
    dl645rd_meterchip,      //FORMAT_0E
    0x00,                   //FORMAT_0F
    dl645rd_report_stat,    //FORMAT_10

};

static const CODE data_check_fun data_645write_table[] =
{
    0x00,                   //FORMAT_00
    dl645wt_date,           //FORMAT_01
    dl645wt_time,           //FORMAT_02
    dl645wt_datetime,       //FORMAT_03
    dl645wt_chgtime,        //FORMAT_04
    dl645wt_meteraddr,      //FORMAT_05
    dl645wt_hex_bcd,        //FORMAT_06
    0x00,                   //FORMAT_07
    dl645wt_ram,            //FORMAT_08
    dl645wt_loction,        //FORMAT_09
    dl645wt_blanceday,      //FORMAT_0A
    dl645wt_runbyte,        //FORMAT_0B
    dl645wt_hex_string,     //FORMAT_0C
    dl645wt_daytable,       //FORMAT_0D 
    dl645wt_meterchip,      //FORMAT_0E
    dl645wt_reset_report_state,      //FORMAT_0F
    0x00,                   //FORMAT_10

};


static const uint8_t CODE data_check_fun_num = sizeof(data_645read_table) / sizeof(data_645read_table[0]);

uint8_t CODE(*find_check_rd_fun(uint8_t index))(void *instance, uint32_t addr, uint8_t *, uint8_t *)
{
    return data_645read_table[index];
}

uint8_t CODE(*find_check_wt_fun(uint8_t index))(void *instance, uint32_t addr, uint8_t *, uint8_t *)
{
    return data_645write_table[index];
}

uint8_t dl645rd_chg_data(void *instance, uint32_t addr, uint8_t format, uint8_t *pbuf, uint8_t *len)
{
    uint8_t      result;
    uint8_t CODE (*format_fun)(void *instance, uint32_t addr, uint8_t *, uint8_t *);

    format_fun = find_check_rd_fun(format);
    if (0 != format_fun)
    {
        result = format_fun(instance, addr, pbuf, len);
        return result;
    }

    return 1;
}

uint8_t dl645wt_chg_data(void *instance, uint32_t addr, uint8_t format, uint8_t *pbuf, uint8_t *len)
{
    uint8_t      result;
    uint8_t CODE (*format_fun)(void *instance, uint32_t addr, uint8_t *, uint8_t *);

    format_fun = find_check_wt_fun(format);
    if (0 != format_fun)
    {
        result = format_fun(instance, addr, pbuf, len);
        return result;
    }

    return 1;
}

