
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "domains/power_control/tariff/tariff.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "targets/metering/stategrid_single/app/tariff_lookup.h"
#include "domains/common/timer.h"
#include "components/services/time_format/time_format.h"
#include "targets/metering/stategrid_single/app/events/events_applications.h"
#include "components/profiles/stategrid_single/include/tariff_applications.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/core/utils/utils.h"
//dependencies
    //1.user define
    //2.mesg[秒]

static void tariff_now_datetime(const struct tm* time, nd_datetime_t* out)
{
    out->second = time->tm_sec;
    out->minute = time->tm_min;
    out->hour = time->tm_hour;
    out->day = time->tm_mday;
    out->month = (uint8_t)(time->tm_mon + 1);
    out->year = (uint16_t)(time->tm_year + 1900);
}

unsigned long GetTotalMin( unsigned char* Addr )
{
    //min,hour,day,mon,year
	unsigned long Min,Hour,Day;

	Day = GetTotalDay( Addr+2 );
	Hour =  *(Addr+1);
	Min =  *Addr ;
	Min = Min + Hour*60 + Day*60*24;
	return Min;
}

void rtc_get_from_tm(void *instance, uint8_t* p)
{
    unsigned long temp = 0;
    *p = (&((stategrid_context_t *)instance)->time)->tm_sec;
    *(p+1) = (&((stategrid_context_t *)instance)->time)->tm_min;
    *(p+2) = (&((stategrid_context_t *)instance)->time)->tm_hour;
    *(p+3) = (&((stategrid_context_t *)instance)->time)->tm_mday;
    *(p+4)= (&((stategrid_context_t *)instance)->time)->tm_mon + 1;
    temp = (&((stategrid_context_t *)instance)->time)->tm_year + 1900;
    memcpy((uint8_t*)(p+5), (uint8_t*)&temp, 2);
}

//tm 转 698 rtc  (hex)   ssmmhhDDMMYYYY 7字节  hex
void rtc_format_change_from_tm(struct tm *time, uint8_t* p)
{
    unsigned long temp = 0;
    *p = time->tm_sec;
    *(p+1) = time->tm_min;
    *(p+2) = time->tm_hour;
    *(p+3) = time->tm_mday;
    *(p+4)= time->tm_mon + 1;
    temp = time->tm_year + 1900;
    memcpy((uint8_t*)(p+5), (uint8_t*)&temp, 2);
}

//ss mm hh DD MM YY    6 字节BCD
void rtc_format_change_from_tm_BCD(struct tm *time, uint8_t* p)
{
    unsigned long temp = 0;
    *p = BYTE_BCD((uint8_t)time->tm_sec);
    *(p+1) = BYTE_BCD((uint8_t)time->tm_min);
    *(p+2) = BYTE_BCD((uint8_t)time->tm_hour);
    *(p+3) = BYTE_BCD((uint8_t)time->tm_mday);
    *(p+4)= BYTE_BCD((uint8_t)time->tm_mon + 1);
    temp = time->tm_year + 1900;
    if (temp > 2000)
    {
        temp -= 2000;
    }
    else
    {
        temp = 0;
    }
    *(p+5)= BYTE_BCD((uint8_t)temp);
}

void FeeTable_Change(void *instance, void *pipeline)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

	unsigned char i,j;
	unsigned long CurrentTime,ChangeTime,addr=0,s_index;
    unsigned int year;
    uint8_t Buf[50];
    uint8_t tmp[10] = {0}; 
    uint8_t payload[20] = {0};

//	ptr = (unsigned char*)&mbase_cb->SeasonTable;
    Buf[0] = (&((stategrid_context_t *)instance)->time)->tm_min; //min,hour,day,mon,year
    Buf[1] = (&((stategrid_context_t *)instance)->time)->tm_hour;
    Buf[2] = (&((stategrid_context_t *)instance)->time)->tm_mday;
    Buf[3] = (&((stategrid_context_t *)instance)->time)->tm_mon+1;
    Buf[4] = (unsigned char)((&((stategrid_context_t *)instance)->time)->tm_year+1900 - 2000);
	CurrentTime = GetTotalMin( Buf );

	for( i=0;i<2;i++ )
	{
        addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + SeasonTable_Changetime + i);
        nd_get_index_port(port, addr, Buf, 7);
        Buf[6] = 0;
        year = ((uint16_t)Buf[0]<<8) + Buf[1];
        Buf[1] = (uint8_t)(year-2000);
        
        mem_swap_cpy((uint8_t*)&Buf[7], (uint8_t*)&Buf[1], 5);
		ChangeTime = GetTotalMin( (uint8_t*)&Buf[7] );//min,hour,day,mon,year

        nd_mbase_Disp12(nd_mb_mbase(instance)) = 0;
		if(( Time_Format_Check( (uint8_t*)&Buf[4] ) ) || (Date_Format_Check((uint8_t*)&Buf[9])))//切换时间合法性判断
			continue;
		if( CurrentTime >= ChangeTime )
		{
			switch( i )
			{
				case 0:					
                    //记录 时区表切换冻结
                    uint32_to_buf_msb(0x20210200, &payload[0]);
                    payload[4] = 8; //data len
                    payload[5] = 0x1C;//TYPE_date_time_s;
                    rtc_format_change_from_tm((&((stategrid_context_t *)instance)->time),tmp);
                    tmp[0] = 0; //sec = 0;
                    mem_swap_cpy(&payload[6], &tmp[0], 7);
                    recv_record_process(instance, SeasonTabCutFreeze, payload);
                    //send_event_mesg_pro(instance, NULL, SeasonTabCutFreeze, NULL, 1);
					
					nd_mbase_Fee(nd_mb_mbase(instance)) |= (F_TOUChange+F_DAYTABChange);
                    for(j=0; j<14; j++)
                    {
                        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Season_Table1+j);  //读取备用套时区表
                        nd_get_index_port(port, s_index, (uint8_t*)&Buf[j*3], 3);
                        
                        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Season_Table0+j);  //覆盖当前时区表
                        nd_set_index_port(port, s_index, (uint8_t*)&Buf[j*3], 3);
                    }
                    nd_mbase_PortTouCut(nd_mb_mbase(instance)) = 1;
					break;
				case 1:
				    //记录 日时段表切换冻结
                    uint32_to_buf_msb(0x20210200, &payload[0]);
                    payload[4] = 8; //data len
                    payload[5] = 0x1C;//TYPE_date_time_s;
                    rtc_format_change_from_tm((&((stategrid_context_t *)instance)->time),tmp);
                    tmp[0] = 0; //sec = 0;
                    mem_swap_cpy(&payload[6], &tmp[0], 7);
                    recv_record_process(instance, DayTabCutFreeze, payload);
					//send_event_mesg_pro(instance, NULL, , NULL, 1);
					
					nd_mbase_Fee(nd_mb_mbase(instance)) |= F_TOUChange;
                    for(j=0; j<8; j++)
                    {
                        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Day_Table10 + j);
                        nd_get_index_port(port, s_index, Buf, 42);
                        
                        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Day_Table00 + j);
                        nd_set_index_port(port, s_index, Buf, 42);
                    }
					break;
                default:
					break;
			}
            
			memset( Buf, 0x00, 6 );
            Buf[6] = 0xFF;
            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + SeasonTable_Changetime + i);
            nd_set_index_port(port, addr, Buf, 7);
		}
        else
        {
            if(i == 1)  
            {   
                nd_mbase_Disp12(nd_mb_mbase(instance)) = 1;    //时段表切换时间是未来时
            }
        }
	}
}


void GetFeeTab(void *instance, void *pipeline)
{
    nd_datetime_t now;
    uint8_t day_table;

    tariff_now_datetime((&((stategrid_context_t *)instance)->time), &now);
    if (tariff_lookup_reload(instance) != 0)
    {
        return;
    }

    day_table = tariff_lookup_day_table(&now);
    if (nd_mbase_DayTableNo(nd_mb_mbase(instance)) != day_table)
    {
        nd_mbase_PortTouCut(nd_mb_mbase(instance)) = 1;
    }
    nd_mbase_DayTableNo(nd_mb_mbase(instance)) = day_table;
    nd_mbase_Fee(nd_mb_mbase(instance)) |= F_TOUChange;
}

void GetTOUFee(void *instance, void *pipeline)
{
    nd_datetime_t now;
    uint8_t fee, period_changed;

    if (nd_mbase_DayTableNo(nd_mb_mbase(instance)) == 0) nd_mbase_DayTableNo(nd_mb_mbase(instance)) = 1;
    if (nd_mbase_DayTableNo(nd_mb_mbase(instance)) > ND_TARIFF_MAX_DAY_TABLES) nd_mbase_DayTableNo(nd_mb_mbase(instance)) = ND_TARIFF_MAX_DAY_TABLES;

    tariff_now_datetime((&((stategrid_context_t *)instance)->time), &now);
    if (tariff_lookup_reload(instance) != 0)
    {
        return;
    }

    fee = tariff_lookup_fee(nd_mbase_DayTableNo(nd_mb_mbase(instance)), &now, &period_changed);
    nd_mbase_TouBefNo(nd_mb_mbase(instance)) = fee;

    if (nd_mbase_TOUNo(nd_mb_mbase(instance)) != fee)
    {
        nd_mbase_PortTouCut(nd_mb_mbase(instance)) = 1;
    }
    nd_mbase_TOUNo(nd_mb_mbase(instance)) = fee;

    if (period_changed && (nd_mbase_MulPortMode(nd_mb_mbase(instance)) == F_PortTouCut))
    {
        nd_mbase_PortTouCut(nd_mb_mbase(instance)) = 1;
    }
}

void TouFeePro(void *instance, void *pipeline)
{
    
    nd_mbase_PortTouCut(nd_mb_mbase(instance)) = 0;
    
    if( nd_mbase_Fee(nd_mb_mbase(instance)) & F_ChangeTmOn )
	{
		nd_mbase_Fee(nd_mb_mbase(instance)) &= ~F_ChangeTmOn;
		FeeTable_Change(instance, pipeline);
	}

	if( nd_mbase_Fee(nd_mb_mbase(instance)) & F_DAYTABChange )
	{
		nd_mbase_Fee(nd_mb_mbase(instance)) &= ~F_DAYTABChange;
		GetFeeTab(instance, pipeline);
	}

    if(nd_mbase_Fee(nd_mb_mbase(instance)) & F_TOUChange)
    {
        nd_mbase_Fee(nd_mb_mbase(instance)) &= ~F_TOUChange;
        GetTOUFee(instance, pipeline);
    }

   
    if( (nd_mbase_PortTouCut(nd_mb_mbase(instance))) && (nd_mbase_MulPortMode(nd_mb_mbase(instance)) == F_PortTouCut) )
    {
        opreate_second_pluse(2);
        nd_timer_start_one(stategrid_timer_port(instance),
                           ND_TIMER_MULTIFUNCTION_PORT, 8);
    }
}

void Rtc_Prossecc(void *instance, void *pipeline)
{
//    uint8_t buf[7];
    
    
    if( *(&((stategrid_context_t *)instance)->ac_power_status) == ND_WIRE_POWER_ON )
    {
        if((&((stategrid_context_t *)instance)->time)->tm_sec != 20)//每分鐘的20秒對時
        {
            (&((stategrid_context_t *)instance)->time)->tm_sec++;
            
            rtc_tm_normalize((&((stategrid_context_t *)instance)->time));
        }
        else
        {
            read_mcu_rtc(0x00, (&((stategrid_context_t *)instance)->time));
        }
        
        if((&((stategrid_context_t *)instance)->time)->tm_sec == 0)
        {
            nd_mbase_Fee(nd_mb_mbase(instance)) |= F_TOUChange + F_ChangeTmOn + F_DAYTABChange;
        }
    }
    else
    {
        (&((stategrid_context_t *)instance)->time)->tm_sec++;
        rtc_tm_normalize((&((stategrid_context_t *)instance)->time));
    }
    
    if(((&((stategrid_context_t *)instance)->time)->tm_hour == 0) && ((&((stategrid_context_t *)instance)->time)->tm_min == 0) && ((&((stategrid_context_t *)instance)->time)->tm_sec == 0))
    {
        nd_mbase_boardadjtime(nd_mb_mbase(instance)) = 0;
        if((&((stategrid_context_t *)instance)->time)->tm_year == 200) //2100年时立即归为2000年
        {
            (&((stategrid_context_t *)instance)->time)->tm_year = 100;
        }
    }
/*    if((&((stategrid_context_t *)instance)->time)->tm_min == 0)
    {
        nd_mbase_Fee(nd_mb_mbase(instance)) |= F_ChangeTmOn + F_DAYTABChange;
    }*/
}


