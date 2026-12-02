#include "targets/stategrid_meter/persistence/meter_record.h"
#include "domain/tariff/tariff.h"
#include "targets/stategrid_meter/app/meter_flags.h"
#include "targets/stategrid_meter/persistence/meter_base_view.h"
#include "645id_table.h"
#include "port.h"
#include "components/core/types/utils.h"
#include "targets/stategrid_meter/app/events/gs_record.h"
#include "targets/stategrid_meter/app/adapters/fr_645_report.h"
#include "cpu_surport.h"
#include "targets/stategrid_meter/app/tariff/tariff_applications.h"
#include "targets/stategrid_meter/app/resource_blocks.h"
#include "infra/soc/v85xxp/v8500/v85xxp_system.h"
#include "targets/stategrid_meter/app/metering/metering_applications.h"
#include "targets/stategrid_meter/mapper_698/factory_cfg.h"
#include "targets/stategrid_meter/mapper_698/mapper_698.h"
#include "targets/stategrid_meter/app/stategrid_context.h"

typedef uint8_t (*data_check_fun)(void *instance, uint32_t addr, uint8_t *, uint8_t *);


int dl645_table_get(uint32_t id, uintptr_t *addr, uint16_t *format,
                     uint32_t *info)
{
    switch (id)
    {
    case 0x04000101:
        *addr = 0xFFFF;
        *format = FORMAT_01;
        *info = CommData_WR + CommData_RAM + CommData_SECONDLY + 4;
        return 1;

    case 0x04000102:
        *addr = 0xFFFF;
        *format = FORMAT_02;
        *info = CommData_WR + CommData_RAM + CommData_SECONDLY + 3;
        return 1;

    case 0x0400010C:
        *addr = 0xFFFF;
        *format = FORMAT_03;
        *info = CommData_WR + CommData_RAM + CommData_SECONDLY + 7;
        return 1;

    case 0x04000106:
        *addr = SeasonTable_Changetime;
        *format = FORMAT_04;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 5;
        return 1;

    case 0x04000107:
        *addr = DayTable_Changetime;
        *format = FORMAT_04;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 5;
        return 1;

    case 0x04000201:
        *addr = SeasonDay_Para;
        *format = FORMAT_06;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000202:
        *addr = SeasonDay_Para+1;
        *format = FORMAT_06;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000203:
        *addr = SeasonDay_Para+2;
        *format = FORMAT_06;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000204:
        *addr = SeasonDay_Para+3;
        *format = FORMAT_06;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000205:
        *addr = SeasonDay_Para+4;
        *format = FORMAT_06;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2;
        return 1;

    case 0x04000207:
        *addr = Step_Num;
        *format = FORMAT_06;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000301:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000302:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000303:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000304:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000305:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000306:
        *addr = Meter_CT;
        *format = FORMAT_06;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 3;
        return 1;

    case 0x04000307:
        *addr = Meter_PT;
        *format = FORMAT_06;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 3;
        return 1;

    case 0x04000308:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000401:
        *addr = 0xFFFF;
        *format = FORMAT_05;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 6;
        return 1;

    case 0x04000402:
        *addr = 0xFFFF;
        *format = FORMAT_07;
        *info = CommData_WR + CommData_E2PROM + CommData_PROGRAM + 6;
        return 1;

    case 0x04000403:
        *addr = ASCII_AssetsMan;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 32;
        return 1;

    case 0x04000404:
        *addr = ASCII_Un;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_FACTORY + 6;
        return 1;

    case 0x04000405:
        *addr = ASCII_Ib;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_FACTORY + 6;
        return 1;

    case 0x04000406:
        *addr = ASCII_Imax;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_FACTORY + 6;
        return 1;

    case 0x04000407:
        *addr = ASCII_AccuracyClass1;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_FACTORY + 4;
        return 1;

    case 0x04000409:
        *addr = Meter_Const1;
        *format = FORMAT_06;
        *info = CommData_WR + CommData_E2PROM + CommData_FACTORY + 3;
        return 1;

    case 0x0400040B:
        *addr = ASCII_MeterType;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_FACTORY + 10;
        return 1;

    case 0x0400040C:
        *addr = Produced_Date645;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_FACTORY + 10;
        return 1;

    case 0x0400040D:
        *addr = ASCII_ptl645_Version;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_FACTORY + 16;
        return 1;

    case 0x0400040E:
        *addr = User_Number;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_FACTORY + 6;
        return 1;

    case 0x0400040F:
        *addr = 0xFFFF;
        *format = FORMAT_09;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 11;
        return 1;

    case 0x04000501:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_R + CommData_RAM + 2;
        return 1;

    case 0x04000502:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_R + CommData_RAM + 2;
        return 1;

    case 0x04000503:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_R + CommData_RAM + 2;
        return 1;

    case 0x04000504:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_R + CommData_RAM + 2;
        return 1;

    case 0x04000507:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_R + CommData_RAM + 2;
        return 1;

    case 0x040005FF:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_R + CommData_RAM + 14;
        return 1;

    case 0x04000601:
        *addr = Measure_Mode;
        *format = FORMAT_0C;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000705:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000703:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000701:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000801:
        *addr = Weekend;
        *format = FORMAT_0C;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000802:
        *addr = WeekendFee;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000901:
        *addr = LoadRec_Mode;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000902:
        *addr = TimeFroze_Mode;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000903:
        *addr = InsFroze_Mode;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000904:
        *addr = AppointFroze_Mode;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000905:
        *addr = HourFroze_Mode;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000906:
        *addr = DayFroze_Mode;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04000A01:
        *addr = LoadRec_Time;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 4;
        return 1;

    case 0x04000A02:
        *addr = LoadRec_Inv1;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2;
        return 1;

    case 0x04000A03:
        *addr = LoadRec_Inv2;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2;
        return 1;

    case 0x04000A04:
        *addr = LoadRec_Inv3;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2;
        return 1;

    case 0x04000A05:
        *addr = LoadRec_Inv4;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2;
        return 1;

    case 0x04000B01:
        *addr = Balance_Time;
        *format = FORMAT_0A;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2;
        return 1;

    case 0x04000B02:
        *addr = Balance_Time+1;
        *format = FORMAT_0A;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2;
        return 1;

    case 0x04000B03:
        *addr = Balance_Time+2;
        *format = FORMAT_0A;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2;
        return 1;

    case 0x04000C03:
        *addr = Meter_02Password;
        *format = FORMAT_00;
        *info = CommData_W + CommData_E2PROM + CommData_SECONDLY + 4;
        return 1;

    case 0x04000C05:
        *addr = Meter_04Password;
        *format = FORMAT_00;
        *info = CommData_W + CommData_E2PROM + CommData_SECONDLY + 4;
        return 1;

    case 0x04001101:
        *addr = MeterRunWord;
        *format = FORMAT_0B;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04001104:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 8;
        return 1;

    case 0x04001201:
        *addr = HourFroze_StartTime;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 5;
        return 1;

    case 0x04001202:
        *addr = HourFroze_Inv;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04001203:
        *addr = DayFroze_Time;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2;
        return 1;

    case 0x04001401:
        *addr = Remote_RelayOffTime;
        *format = FORMAT_06;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2;
        return 1;

    case 0x04001402:
        *addr = ImaxProtectValue;
        *format = FORMAT_06;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 3;
        return 1;

    case 0x04001403:
        *addr = ImaxProtectTime;
        *format = FORMAT_06;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2;
        return 1;

    case 0x04001404:
        *addr = IrAuthenTime;
        *format = FORMAT_06;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04001405:
        *addr = ReportRstTime;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04001501:
        *addr = 0xFFFF;
        *format = FORMAT_10;
        *info = CommData_R  + 12;
        return 1;

    case 0x04001503:
        *addr = 0xFFFF;
        *format = FORMAT_0F;
        *info = CommData_W  + 12;
        return 1;

    case 0x04100901:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04090801:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2;
        return 1;

    case 0x04090802:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1;
        return 1;

    case 0x04800001:
        *addr = ASCII_SoftWareNo;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_FACTORY + 32;
        return 1;

    case 0x04800002:
        *addr = ASCII_HardWareNo;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_FACTORY + 32;
        return 1;

    case 0x04800003:
        *addr = ASCII_Factor;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_FACTORY + 32;
        return 1;

    case 0x04800004:
        *addr = SoftWareNo_645;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_FACTORY + 8;
        return 1;

    case 0xA6000300:
        *addr = ADJ_Pgain0;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM_BP + CommData_FACTORY + 8;
        return 1;

    case 0xA6000301:
        *addr = ADJ_Pgain1;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM_BP + CommData_FACTORY + 8;
        return 1;

    case 0xA6000303:
        *addr = ADJ_K;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM_BP + CommData_FACTORY + 24;
        return 1;

    case 0xA6000305:
        *addr = ADJ_Other;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM_BP + CommData_FACTORY + 4;
        return 1;

    case 0xA6000306:
        *addr = 0xFFFF;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_FACTORY + 4;
        return 1;

    case 0xA6000307:
        *addr = 0xFFFF;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_FACTORY + 18;
        return 1;

    case 0xA6000309:
        *addr = Un_Cmp_Value;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM_BP + CommData_FACTORY + 8;
        return 1;

    case 0xA6011054:
        *addr = ResetCount;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_FACTORY + 4;
        return 1;

    case 0xA601100F:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_RAM + 4;
        return 1;

    case 0xA8000100:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_RAM + 1;
        return 1;

    case 0xA8000105:
        *addr = 0xFFFF;
        *format = FORMAT_00;
        *info = CommData_W + CommData_FACTORY + 0;
        return 1;

    case 0xA8001001:
        *addr = (uintptr_t)FirmWareVersion;
        *format = FORMAT_00;
        *info = CommData_R + CommData_RAM + 20;
        return 1;

    case 0xA8F00002:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_E2PROM + 4;
        return 1;

    case 0xA8F00003:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_RAM + 2;
        return 1;

    case 0xA8F00051:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + 2;
        return 1;

    case 0xA8F00052:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_E2PROM + 1;
        return 1;

    case 0xA8F00053:
        *addr = 0xFFFF;
        *format = FORMAT_00;
        *info = CommData_WR + 6;
        return 1;

    case 0xA8F00055:
        *addr = 0xFFFF;
        *format = FORMAT_08;
        *info = CommData_WR + CommData_RAM + 2;
        return 1;

    case 0xA8F000FF:
        *addr = 0xFFFF;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + 0xFF;
        return 1;

    case 0xA8000200:
        *addr = 0xFFFF;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM + CommData_FACTORY + 8;
        return 1;

    case 0xA8000202:
        *addr = 0xFFFF;
        *format = FORMAT_00;
        *info = CommData_W + CommData_FACTORY+ 0;
        return 1;

    case 0xA8000203:
        *addr = ADJ_Pgain0;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM_BP + CommData_FACTORY + 8;
        return 1;

    case 0xA8000204:
        *addr = ADJ_Pgain1;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM_BP + CommData_FACTORY + 8;
        return 1;

    case 0xA8000208:
        *addr = 0xFFFF;
        *format = FORMAT_00;
        *info = CommData_W + CommData_FACTORY + 52;
        return 1;

    case 0xA800020A:
        *addr = ADJ_K;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_E2PROM_BP + CommData_FACTORY + 20;
        return 1;

    case 0xA800020B:
        *addr = 0xFFFF;
        *format = FORMAT_00;
        *info = CommData_W + CommData_FACTORY + 8;
        return 1;

    case 0xA800020C:
        *addr = 0xFFFF;
        *format = FORMAT_0E;
        *info = CommData_WR + CommData_FACTORY + 5;
        return 1;

    case 0xA8000101:
        *addr = 0xFFFF;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_RAM + CommData_FACTORY + 1;
        return 1;

    case 0xA8000102:
        *addr = 0xFFFF;
        *format = FORMAT_00;
        *info = CommData_W + CommData_RAM + CommData_FACTORY + 1;
        return 1;

    case 0xA8000103:
        *addr = 0xFFFF;
        *format = FORMAT_00;
        *info = CommData_R + CommData_RAM + 6;
        return 1;

    case 0xA8FFFFF0:
        *addr = 0xFFFF;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_FACTORY + 4;
        return 1;

    case 0xA8FFFFF1:
        *addr = 0xFFFF;
        *format = FORMAT_00;
        *info = CommData_WR + CommData_FACTORY + 4;
        return 1;

    default:
        return 0;
    }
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
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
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
    
    memcpy(databuf, nd_mb_tsa(instance), 6);
    
    return 0;
}

static uint8_t dl645rd_hex_bcd(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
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
    mem_swap_cpy(databuf, nd_mb_meter_no(instance), 6);
    return 0;
}

const uint8_t baud645[8] = {0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80};
const uint8_t baud698[8] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x06, 0x07, 0x00};
static uint8_t dl645rd_ram(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t id=0,StAddr=0, s_index = 0;
    uint8_t i=0,j,index=0, Baut = 0;
    uint16_t sate=0,sate1=0;
    
    memcpy((uint8_t *)&id, databuf-4, 4);
    switch(id)
    {
        case 0x04000301:    //轮显屏数
            *databuf = BYTE_BCD(nd_mb_lcd_autodis_list_num(instance));
            break;
        case 0x04000302:    //轮显每屏时间
            WORD_BCD2(databuf, nd_mb_lcd_autodis_keep_sec(instance));
            break;
        case 0x04000303:    //电能小数位数
            *databuf = BYTE_BCD(nd_mb_energy_point(instance));
            break;
        case 0x04000304:    //功率小数尾数
            *databuf = BYTE_BCD(nd_mb_power_point(instance));
            break;
        case 0x04000305:    //按显屏数
            *databuf = BYTE_BCD(nd_mb_lcd_keydis_list_num(instance));
            break;
        case 0x04000308:    //全显时间
            *databuf = BYTE_BCD(nd_mb_lcd_poweron_all_dis_time(instance));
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
                mem_swap_cpy((uint8_t*)&sate, (uint8_t*)&nd_mb_run_state(instance)[index], 2);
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
                    mem_swap_cpy((uint8_t*)&sate, (uint8_t*)&nd_mb_run_state(instance)[j], 2);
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
            ndv_memcopy(databuf, nd_mb_report_mode_645(instance), 8);
            break;
        case 0x04100901:    //按键显示每屏时间
            WORD_BCD2(databuf, nd_mb_lcd_keydis_keep_sec(instance));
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
                if(nd_mb_baut_rs485(instance) == baud698[i])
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
            sate = nd_mb_over_current_threshold(instance)/1000;
            WORD_BCD2(databuf, sate);
            break;
        case 0x04090802:    //过流事件阈值
            *databuf = BYTE_BCD(nd_mb_over_current_duration_para(instance));
            break;
        case 0xA8000100:    //工厂模式
            *databuf = nd_mb_factor_mode(instance);
            if(nd_mb_factor_mode(instance) == true)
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
            //memcpy(databuf, (uint8_t *)&nd_mb_metertype(instance), 2);
            break;
        case 0xA8F00002:    //背光配置字
            memset(databuf, 0, 4);
            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Blt_Alarm_Byte);
            nd_get_index_port(port, addr, (uint8_t*)databuf, 4); 
            //memcpy(databuf, (uint8_t *)&nd_mb_blt_alarm(instance), 2);
            break;
        case 0xA8F00051://掉电主动上报的阈值时间(秒)hex  0x0E10
            memcpy(databuf, (uint8_t*)&nd_mb_active_report_sec_limit(instance), 2 );        
            break; 
        case 0xA8F00052://工频防潜开关
            *databuf = nd_mb_no_filt(instance);
            break;
        case 0xA8F00055:    //电能定量保存阈值格式hex--0.01kwh
            memcpy(databuf, (uint8_t *)&nd_mb_ec_save_diff(instance), 2);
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
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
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
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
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
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t s_index = 0;
 
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
    nd_get_index_port(port, s_index, databuf, 1);
    
    if(nd_mb_relay_ctl_mode(instance) == 0)   //（0：脉冲式，1：保持式）
        *databuf |= 0x01;
    else if(nd_mb_relay_ctl_mode(instance) == 1)
        *databuf &= ~0x01;

    if((nd_mb_metertype(instance) & F_ExternRelay_En) == 0) //内置 固定为0
    {
        *databuf &= ~0x01;
    }

    
    if(nd_mb_lcd_12_mean(instance) == 1)  // 0显示当前套、备用套时段; 1显示当前套、备用套费率
        *databuf |= 0x02;
    else
        *databuf &= ~0x02;
    
    return 0;
}

static uint8_t dl645rd_hex_string(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t i=0,word=0;
    uint32_t addr1 = 0;
    
    switch(addr)
    {
        case Measure_Mode:  //组合特征字
            word = nd_mb_active_energy_cal_word(instance);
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
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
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
        nd_mb_boardadjtime(instance) = 0;
    }

    record_event_no_mesg_pro(instance, NULL, SetTimeS, NULL, 1);// 校时记录
    after_Time_set_hook(instance);
    
    return 0;
}

static uint8_t dl645wt_time(void *instance, uint32_t addr, uint8_t *prx, uint8_t *length)
{
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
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
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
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
        nd_mb_boardadjtime(instance) = 0;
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
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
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
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t s_index=0;
    
    memcpy(nd_mb_tsa(instance), prx, 6);
    
    s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
            nd_mb_offset_tsa());
    nd_set_offset_port(port, s_index, nd_mb_tsa(instance), 6); 
    
    return 0;
}

static uint8_t dl645wt_hex_bcd(void *instance, uint32_t addr, uint8_t *prx, uint8_t *length)
{
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);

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
            mem_swap_cpy((uint8_t *)&nd_mb_prot_time(instance), (uint8_t*)&temp, 2);
            if(nd_mb_imaxmin(instance) > 0)   //过流中修改时间，刷新
                nd_mb_imaxmin(instance) = nd_mb_prot_time(instance)*60;

            break;
            
        case ImaxProtectValue: 
            mem_swap_cpy((uint8_t*)&nd_mb_i_prot(instance), (uint8_t*)&temp, 4);
            break;
        
        case Remote_RelayOffTime: 
            mem_swap_cpy((uint8_t *)&temp_u16, (uint8_t*)&temp, 2);
            if(nd_mb_alarmmin(instance) > 0)   //延时中刷新
            {
                nd_mb_alarmmin(instance) = temp_u16*60;   
            }
            break;
            
        default:
            break;
    }

    
    return 0;
}

static uint8_t dl645wt_ram(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
    
    uint32_t id=0,s_index=0,dt=0;
    uint16_t temp=0;
    
    memcpy((uint8_t *)&id, databuf-12, 4);
    
    switch(id)
    {
        case 0x04000301:    //轮显屏数
            nd_mb_lcd_autodis_list_num(instance) = BCD_BYTE(*databuf);
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_lcd_autodis_list_num());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mb_lcd_autodis_list_num(instance), 1);
            break;
        case 0x04000302:    //轮显每屏时间
            memcpy((uint8_t*)&temp, databuf, 2);
            nd_mb_lcd_autodis_keep_sec(instance) = word_bcd_to_hex(temp);
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_lcd_autodis_keep_sec());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mb_lcd_autodis_keep_sec(instance), 2);
            break;
        case 0x04000303:    //电能小数位数
            nd_mb_energy_point(instance) = BCD_BYTE(*databuf);
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_energy_point());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mb_energy_point(instance), 1);
            break;
        case 0x04000304:    //功率小数尾数
            nd_mb_power_point(instance) = BCD_BYTE(*databuf);
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_power_point());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mb_power_point(instance), 1);
            break;
        case 0x04000305:    //按显屏数
            nd_mb_lcd_keydis_list_num(instance) = BCD_BYTE(*databuf);
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_lcd_keydis_list_num());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mb_lcd_keydis_list_num(instance), 1);
            break;
        case 0x04000308:    //全显时间
            nd_mb_lcd_poweron_all_dis_time(instance) = BCD_BYTE(*databuf);
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_lcd_poweron_all_dis_time());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mb_lcd_poweron_all_dis_time(instance), 1);
            break;
        case 0x04000701:    //紅外波特率設置無效
            break;
        case 0x04000705:    //plc波特率
            switch( *databuf )
            {
                case 0x02:  //600
                    nd_mb_baut_plc(instance) = 1;
                    break;
                case 0x04:  //1200
                    nd_mb_baut_plc(instance) = 2;
                    break;
                case 0x08:  //2400
                    nd_mb_baut_plc(instance) = 3;
                    break;
                case 0x10:  //4800
                    nd_mb_baut_plc(instance) = 4;
                    break;
                case 0x20:  //9600
                    nd_mb_baut_plc(instance) = 6;
                    break;
                case 0x40:  //19200
                    nd_mb_baut_plc(instance) = 7;
                    break;
            }
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_baut_plc());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mb_baut_plc(instance), 1);
            nd_mb_baud_chg(instance) = 0x02;  //更新串口波特率  
            break;
        case 0x04000703:    //485波特率
            switch( *databuf )
            {
                case 0x02:  //600
                    nd_mb_baut_rs485(instance) = 1;
                    break;
                case 0x04:  //1200
                    nd_mb_baut_rs485(instance) = 2;
                    break;
                case 0x08:  //2400
                    nd_mb_baut_rs485(instance) = 3;
                    break;
                case 0x10:  //4800
                    nd_mb_baut_rs485(instance) = 4;
                    break;
                case 0x20:  //9600
                    nd_mb_baut_rs485(instance) = 6;
                    break;
                case 0x40:  //19200
                    nd_mb_baut_rs485(instance) = 7;
                    break;
            }
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_baut_rs485());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mb_baut_rs485(instance), 1);
            nd_mb_baud_chg(instance) = 0x01;  //更新串口波特率
            break;
        case 0x04001104:  //主动上报模式字
            ndv_memcopy(nd_mb_report_mode_645(instance), databuf, 8);
            //保存 645上报模式字
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
            nd_mb_offset_report_mode_645());
            nd_set_offset_port(port, s_index, (uint8_t*)nd_mb_report_mode_645(instance), 8);

            report_mode_set_from_645(instance, databuf);
            break;
        case 0x04090801:    //过流事件阈值
            memcpy((uint8_t*)&dt, databuf, 2);
            temp = word_bcd_to_hex(dt);
            nd_mb_over_current_threshold(instance) = temp*1000;
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_over_current_threshold());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mb_over_current_threshold(instance), 4);
            break;
        case 0x04090802:    //过流事件阈值
            nd_mb_over_current_duration_para(instance) = BCD_BYTE(*databuf);
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_over_current_duration_para());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mb_over_current_duration_para(instance), 1);
            break;
            
        case 0x04100901:    //按键显示每屏时间
            memcpy((uint8_t*)&temp, databuf, 2);
            nd_mb_lcd_keydis_keep_sec(instance) = word_bcd_to_hex(temp);
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_lcd_keydis_keep_sec());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mb_lcd_keydis_keep_sec(instance), 2);
            break;
        case 0xA8F00002:    //背光报警配置字
            memcpy((uint8_t*)&nd_mb_blt_alarm(instance), databuf, 4);

            s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Blt_Alarm_Byte);
            nd_set_index_port(port, s_index, (uint8_t*)&nd_mb_blt_alarm(instance), 4);
            break;
        case 0xA8F00003:    //多功能配置字
            memcpy((uint8_t*)&nd_mb_metertype(instance), databuf, 2);
            s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + Meter_Type);
            nd_set_index_port(port, s_index, (uint8_t*)&nd_mb_metertype(instance), 2);
            break;
        case 0xA8F00051://掉电主动上报的阈值时间(秒)hex  0x0E10
            memcpy(&nd_mb_active_report_sec_limit(instance), databuf, 2);                
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_active_report_sec_limit());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mb_active_report_sec_limit(instance), 2);//存储至EE  
            break;  
        case 0xA8F00052://工频防潜开关
            nd_mb_no_filt(instance) = *databuf;
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_no_filt());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mb_no_filt(instance), 1);//存储至EE  
            break;
        case 0xA8F00055: //电能定量保存阈值hex       --0.01kwh  
            memcpy((uint8_t*)&nd_mb_ec_save_diff(instance), databuf, 2);
            s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + EC_SaveDiff_E);
            nd_set_index_port(port, s_index, (uint8_t*)&nd_mb_ec_save_diff(instance), 2);
            break;  
    }
    return 0;
}

static uint8_t dl645wt_loction(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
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
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint32_t addr1=0;
    uint8_t buf[2] = {0};
    uint8_t buftmp[30] = {0};
    uint32_t s_index = 0;

    //-保存编程前
    nd_get(instance, 0x41160200, buftmp, 20, NULL);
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
            nd_mb_first_mbill_day_flag(instance) = 0x5A;
            record_event_no_mesg_pro(instance, NULL, BillFreeze, NULL, 1);//
        }
    }

    record_event_no_mesg_pro(instance, NULL, BillDayWrS, NULL, 1);//

    return 0;
}

static uint8_t dl645wt_runbyte(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t s_index =0;
    
    if(*databuf & 0x01)
        nd_mb_relay_ctl_mode(instance) = 0;   //（0：脉冲式，1：保持式）
    else
        nd_mb_relay_ctl_mode(instance) = 1;

    s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
    nd_mb_offset_relay_ctl_mode());
    nd_set_offset_port(port, s_index, &nd_mb_relay_ctl_mode(instance), sizeof(nd_mb_relay_ctl_mode(instance)));  

    
    if(*databuf & 0x02) 
        nd_mb_lcd_12_mean(instance) = 1;  // 0显示当前套、备用套时段; 1显示当前套、备用套费率
    else
        nd_mb_lcd_12_mean(instance) = 0;

    s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
    nd_mb_offset_lcd_12_mean());
    nd_set_offset_port(port, s_index, &nd_mb_lcd_12_mean(instance), sizeof(nd_mb_lcd_12_mean(instance)));  

   
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
    nd_set_index_port(port, s_index, databuf, 1);
    
    return 0;
}

static uint8_t dl645wt_hex_string(void *instance, uint32_t addr, uint8_t *databuf, uint8_t *length)
{
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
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
            nd_get(instance, 0x41120200, tmpbuf, 3, NULL);
            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + BeforSet_ActCom);
            nd_set_index_port(port, addr, tmpbuf, 3);

            nd_mb_active_energy_cal_word(instance) = word;
            s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
                        nd_mb_offset_active_energy_cal_word());
            nd_set_offset_port(port, s_index, (uint8_t*)&nd_mb_active_energy_cal_word(instance), 1);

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
    const nd_resource_port_t *port = stategrid_resource_port((stategrid_context_t *)instance);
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
        
    if (0 == nd_mb_report_stat_already_read645(instance))
    {
        return RS_ERR_OTHERS;
    }

    for (cnt = 0; cnt < 12; cnt++)
    {      
        for (index = 0; index < 8; index++) /*若复位状态字中包含已发生未读事件，返回异常应答，状态位保留*/
        {   
            if ((0 == (databuf[cnt] & (0x01 << index))) && (0 == (nd_mb_report_stat_read_cache645(instance)[cnt] & (0x01 << index)))
                && (nd_mb_report_stat_645(instance)[cnt] & (0x01 << index)))
            {
                return RS_ERR_OTHERS;
            }  

            if ((0 == (databuf[cnt] & (0x01 << index))) && (nd_mb_report_stat_read_cache645(instance)[cnt] & (0x01 << index)))
            {
                nd_mb_report_stat_645(instance)[12 + 8*cnt + index] = 0; 
                report_645stat_reset_from_645(instance, 8*cnt + index);
            }
        }

        nd_mb_report_stat_645(instance)[cnt] &= databuf[cnt];
        nd_mb_report_stat_read_cache645(instance)[cnt] &= databuf[cnt];
    }

    report_645stat_save(instance);        

    nd_mb_report_stat_already_read645(instance) = 0; 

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

