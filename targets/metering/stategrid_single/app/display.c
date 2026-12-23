#include "target.h"
#include "domains/power_control/tariff/tariff.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "resource_ids.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/core/utils/utils.h"
#include "targets/metering/stategrid_single/app/display/display_data_port.h"
#include "components/core/ports/resource_access.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "string.h"
#include "targets/metering/stategrid_single/app/display/backlight.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/board/board_state.h"
#include "domains/common/calendar.h"
#include "lib_conf.h"
#include "cpu_surport.h"
#include "components/profiles/stategrid_single/include/display_applications.h"
#include "components/profiles/stategrid_single/include/tariff_applications.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "infra/soc/v85xxp/v8500/v85xxp_system.h"

#ifdef ND_FIRMWARE_SIM
#include "sim/sim.h"
#undef LCD
#define LCD (nd_sim_lcd())
#endif

static struct tm *display_time(void *instance)
{
    return &((stategrid_context_t *)instance)->time;
}

static uint8_t *display_power_state(void *instance)
{
    return &((stategrid_context_t *)instance)->ac_power_status;
}

static const nd_display_data_port_t *display_data(void *instance)
{
    return ((const stategrid_context_t *)instance)->display_data;
}


/**********************************************************************/
/*  液晶显示程序                                                       */
/***********************************************************************/

/***********************************************************************/
/*  液晶显示段码定义                                                   */
/***********************************************************************/

/***********************************************************************/
/*          0                a                                         */
/*        -----            -----                                       */
/*       |     |          |     |                                      */
/*      4|     |1        f|     |b                                     */
/*       |  5  |          |  g  |                                      */
/*        -----            -----                                       */
/*       |     |          |     |                                      */
/*      6|     |2        e|     |c                                     */
/*       |  3  |          |  d  |                                      */
/*        -----  *7       -----  *p                                    */
/***********************************************************************/
//CON0--CON7
#define 	DS_Chr_0     			0x5F
#define 	DS_Chr_1     			0x06
#define 	DS_Chr_2     			0x6B
#define 	DS_Chr_3     			0x2F
#define 	DS_Chr_4    			0x36
#define 	DS_Chr_5     			0x3D
#define 	DS_Chr_6     			0x7D
#define 	DS_Chr_7     			0x07
#define 	DS_Chr_8     			0x7F
#define 	DS_Chr_9     			0x3F
#define 	DS_Chr_A     			0x77
#define 	DS_Chr_B     			0x7C
#define 	DS_Chr_C     			0x59
#define 	DS_Chr_D     			0x6E
#define 	DS_Chr_E     			0x79
#define 	DS_Chr_F     			0x71

#define		DS_Chr__				0x20
//#define		DS_Chr_C				0x59
//#define		DS_Chr_S				0x3D
	
/*************** CON12 ***************/
#define     DS_Chr_Xiang       		0x80 	//向
#define     DS_Chr_Liang       		0x40 	//量
#define     DS_Chr_GouDian			0x10  	//请购电
#define     DS_Chr_Dot4				0x08  	//P1
#define     DS_Chr_Dot42			0x04  	//P5
#define     DS_Chr_Zong				0x01	//总

/*************** CON13 ***************/
#define     DS_Chr_LaZha			0x80	//拉闸
#define     DS_Chr_Hu				0x40	//户
#define     DS_Chr_FeiLv			0x20	//费率
#define     DS_Chr_Shi				0x10	//时
#define     DS_Chr_P2				0x08	//费率-10
#define     DS_Chr_h              	0x04  	//kwh-h
#define     DS_Chr_L18              0x01  	//P2-费率10

/*************** CON14 ***************/
#define     DS_Chr_T				0x80  	//T
#define     DS_Chr_kW            	0x40
#define     DS_Chr_TouTable2		0x20  	//L16
#define     DS_Chr_UV              	0x10	//V
#define     DS_Chr_IA               0x08	//A
#define     DS_Chr_COS				0x04	//COS
#define     DS_Chr_Hao              0x02	//号
#define     DS_Chr_ChangShu			0x01	//常数

/*************** CON15 ***************/
#define     DS_Chr_TouTable1		0x80    //L15
#define     DS_Chr_Biao       		0x40	//表
#define     DS_Chr_Dot1				0x20	//
#define     DS_Chr_Dot2				0x01    //P3

/*************** CON16 ***************/
#define     DS_Chr_Dot22            0x80    //P6
#define     DS_Chr_Duan          	0x40  	//段
#define     DS_Chr_Dot3             0x10
#define     DS_Chr_Jian            	0x08  	//间
#define     DS_Chr_Dian				0x02	//电
#define     DS_Chr_Fan				0x01	//反

/*************** CON17 ***************/
#define     DS_Chr_Yong				0x80	//用
#define     DS_Chr_Zheng			0x40	//正
#define     DS_Chr_Lock				0x20	//锁
#define     DS_Chr_JieTi            0x04	//阶梯
#define     DS_Chr_Yue              0x02	//月
#define     DS_Chr_KeyProgram		0x01	//

/*************** CON18 ***************/
#define     DS_Chr_P0               0x80 	//
#define     DS_Chr_Lab				0x40 	//小房子
#define     DS_Chr_Shang			0x20 	//上
#define     DS_Chr_Bat				0x10 	//电池欠压
#define     DS_Chr_Comm				0x08 	//485通讯符号
#define     DS_Chr_DangQian         0x04	//当前
#define     DS_Chr_Reverse			0x02	//反向符号
#define     DS_Chr_Nline            0x01	//N

/*************** CON19 ***************/
#define     DS_Chr_Fu               0x80	//负
#define     DS_Chr_Lline			0x40	//L
#define     DS_Chr_CommPLC			0x20

//Info16bit定义
// 6 bits	数据长度
#define	    DispDataLen				0x003F
// 1 bits   数据正负标志
#define		DispData_Sign			0x2000

//显示内容定义
#define		Sign_Null				0
#define		Sign_1					1//1
#define		Sign_2					2//2
#define		Sign_3					3//3
#define		Sign_4					4//4
#define		Sign_5					5//5
#define		Sign_6					6//6
#define		Sign_7					7//7
#define		Sign_8					8//8
#define		Sign_9					9//9
#define		Sign_10					10//10
#define		Sign_11					11//11
#define		Sign_12					12//12
#define		Sign_13					13//13
#define		Sign_14					14//14
#define		Sign_15					15//15
#define		Sign_16					16//16
#define		Sign_17					17//17
#define		Sign_18					18//18


#define		Sign_kWh				19//kwh
#define		Sign_kW					20//kw
#define		Sign_dot1				22//1位小数点
#define		Sign_dot2				23//2位小数点
#define		Sign_dot3				24//3位小数点
#define		Sign_dot4				25//4位小数点
#define		Sign_time				26//： ：
#define		Sign_date				27//- -
#define		Sign_dangqian			28//当前
#define		Sign_yue				29
#define		Sign_shangyue			30//上月
#define		Sign_huhao				31//户号

#define		Sign_FeiLvNum			32//费率号
#define		Sign_changshu		    38//常数
#define		Sign_jieti				39//阶梯
#define		Sign_yong				41//用
#define		Sign_shi				45//时
#define		Sign_jian2				46//间
#define		Sign_duan				47//段
#define		Sign_biaohao			49//表号
#define		Sign_Dianya				53//U-
#define		Sign_Dianliu			54//I-
#define		Sign_Gonglv				55//P-
#define		Sign_Gonglvyinsu		56//PF-
#define		Sign_Linxiandianliu		57//Ib-
#define		Sign_Zuhe				58//组合
#define		Sign_Zhengxiang			59//正向
#define		Sign_Fanxiang			60//反向
#define		Sign_doubledot			62//:
#define		Sign_Jiesuanri			64//结算日
#define		Sign_dianliang			65//电量
#define		Sign_dangqianyue        66//当前月
#define		Sign_Linxian            67
#define		Sign_HuoXian            68

#define		MaxLcd				30

//需要重新定义

//按键


//Info16bit定义
// 6 bits	数据长度
#define	    DispDataLen				0x003F
// 3 bits   数据存储类型
#define 	DispData_RAM			0x0040*Mem_RAM
#define 	DispData_E2PROM			0x0040*Mem_E2PROM
// 2 bits	数据存储格式
#define 	DispData_BCD			0x0200
#define 	DispData_HEX			0x0400
// 1 bits   数据存储位置(按历史记录)
// 1 bits   数据正负标志
#define		DispData_Sign			0x2000

#define	    Mem_RAM                  1
#define	    Mem_FLASH                 2
#define	    Mem_E2PROM               3
#define     MEMVALUE                 0x03

typedef struct
{
    unsigned short  Id; //显示项ID
    unsigned char   Source; //语义数据源, 仅 E2PROM 项使用
    unsigned char   Sequ;//序号
	unsigned int    Info;//数据信息
	uintptr_t       Sign;//显示内容信息（指向显示符号表）
} DISPLAYTAB;

 

typedef struct
{
		unsigned char   Alarm;
		unsigned char   Disp;
		unsigned char   Key;
        unsigned char Run;
} FLAG;


#define Flag (stategrid_board_root()->display.flag)
#define Lcdcon (stategrid_board_root()->display.lcdcon)
#define Buffer (stategrid_board_root()->display.buffer)

//按键

//空表格
const unsigned char  SIGN_NULL[9] = { Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null };
//瞬时量
const unsigned char  SIGN_DIANYA[9] = { Sign_dot1,Sign_Dianya, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null };
const unsigned char  SIGN_DIANLIU[9] = { Sign_dot3,Sign_Dianliu, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null };
const unsigned char  SIGN_LINGXIANDIANLIU[9] = { Sign_dot3,Sign_Linxiandianliu, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null };
const unsigned char  SIGN_GONGLV[9] = { Sign_kW, Sign_dot4, Sign_Gonglv, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null };
const unsigned char  SIGN_GONGLVYINSU[9] = { Sign_dot3,Sign_Gonglvyinsu, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null };
//费率表
//表号
const unsigned char  SIGN_BIAOHAO[9] = { Sign_biaohao, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null };
//户号
const unsigned char  SIGN_HUHAO[9] = { Sign_huhao, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null };
//当前时间
const unsigned char  SIGN_RIQI[9] = { Sign_shi, Sign_jian2, Sign_date, Sign_dangqian, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null };
const unsigned char  SIGN_SHIJIAN[9] = { Sign_shi, Sign_jian2, Sign_time, Sign_dangqian, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null };
const unsigned char  SIGN_CHANGSHU[9] = { Sign_changshu, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null, Sign_Null };

//显示表格定义
const  DISPLAYTAB DisplayTab[] =
{
    //当前时间
    0xA001,     0,     0x00,   DispData_RAM + 3,					                    (uintptr_t)SIGN_RIQI,//日期
    0xA002,     0,     0x00,   DispData_RAM + 3,					                    (uintptr_t)SIGN_SHIJIAN,//时间
    0xA003,     0,     0x00,   DispData_RAM + DispData_HEX + 2,						(uintptr_t)SIGN_DIANYA,//电压
    0xA006,     0,     0x00,   DispData_RAM + DispData_Sign + DispData_HEX + 3,		(uintptr_t)SIGN_DIANLIU,//火线电流
    0xA009,     0,     0x00,   DispData_RAM + DispData_Sign + DispData_HEX + 3,		(uintptr_t)SIGN_LINGXIANDIANLIU,//零线电流
    0xA00A,     0,     0x00,   DispData_RAM + DispData_Sign + DispData_HEX + 3,		(uintptr_t)SIGN_GONGLV,//A相功率
    0xA00B,     0,     0x00,   DispData_RAM + DispData_Sign + DispData_HEX +3,		    (uintptr_t)SIGN_GONGLV,//A相功率
    0xA012,     0,     0x00,   DispData_RAM + DispData_Sign + DispData_HEX +2,		    (uintptr_t)SIGN_GONGLVYINSU,//A相功率因数
    0xA013,     0,     0x00,   DispData_RAM + DispData_Sign + DispData_HEX + 2,		(uintptr_t)SIGN_GONGLVYINSU,//A相功率因数
    
    0xB001,		ND_DISPLAY_ID_METER_ADDRESS,     0x01,   DispData_E2PROM + DispData_BCD +2,						(uintptr_t)SIGN_NULL,//表地址高4位
    0xB002,		ND_DISPLAY_ID_METER_ADDRESS,     0x02,   DispData_E2PROM + DispData_BCD +4,						(uintptr_t)SIGN_NULL,//表地址低8位
    0xB003,		ND_DISPLAY_ID_METER_NUMBER,     0x01,   DispData_E2PROM + DispData_BCD +2,						(uintptr_t)SIGN_BIAOHAO,//表号高4位
    0xB004,		ND_DISPLAY_ID_METER_NUMBER,     0x02,   DispData_E2PROM + DispData_BCD +4,						(uintptr_t)SIGN_BIAOHAO,//表号低8位
    0xB005,		ND_DISPLAY_ID_CUSTOMER_NUMBER,     0x01,   DispData_E2PROM + DispData_BCD +2,						(uintptr_t)SIGN_HUHAO,//客户编号高4位
    0xB006,		ND_DISPLAY_ID_CUSTOMER_NUMBER,     0x02,   DispData_E2PROM + DispData_BCD +4,						(uintptr_t)SIGN_HUHAO,//客户编号低8位
    0xB007,		ND_DISPLAY_ID_METER_CONSTANT,     0x00,   DispData_E2PROM + DispData_HEX +4,						(uintptr_t)SIGN_CHANGSHU,//电表有功常数  
};
#define 	DisplayTabNum		sizeof(DisplayTab)/sizeof(DISPLAYTAB)

typedef struct
{
    unsigned short  Id;     //显示项ID
    unsigned char   oad[4]; //oad
    unsigned char   Sequ;   //序号
} DISPLAYLIST;

const  DISPLAYLIST   Display_List[] = 
{
    0xA001,     0x40,0x00,0x02,0x00,        0x01,   //日期
    0xA002,     0x40,0x00,0x02,0x00,        0x02,   //时间
    0xA003,     0x20,0x00,0x02,0x01,        0x00,   //电压
    0xA006,     0x20,0x01,0x02,0x01,        0x00,   //火线电流
    0xA009,     0x20,0x01,0x04,0x00,        0x00,   //零线电流
    0xA00A,     0x20,0x04,0x02,0x01,        0x00,   //A相功率
    0xA00B,     0x20,0x04,0x02,0x02,        0x00,   //A相功率
    0xA012,     0x20,0x0A,0x02,0x01,        0x00,   //A相功率因数
    0xA013,     0x20,0x0A,0x02,0x02,        0x00,   //A相功率因数
    
    0xB001,		0x40,0x01,0x02,0x00,        0x01,   //表地址高4位
    0xB002,		0x40,0x01,0x02,0x00,        0x02,   //表地址低8位
    0xB003,		0x40,0x02,0x02,0x00,        0x01,   //表号高4位
    0xB004,		0x40,0x02,0x02,0x00,        0x02,   //表号低8位
    0xB005,		0x40,0x03,0x02,0x00,        0x01,   //客户编号高4位
    0xB006,		0x40,0x03,0x02,0x00,        0x02,   //客户编号低8位
    0xB007,		0x41,0x09,0x02,0x00,        0x00,   //电表有功常数  
    
    /************************ 组合电能 ************************/
	//总电能   0xC1FF,     0xC000~0xC00C:总，费率1~12;   0xC000~0xC180:当前~上24月正向总电能
	
	/************************ 正向电能 ************************/
	
	/************************ 反向电能 ************************/
};

#define displaytablenum     sizeof(Display_List)/sizeof(DISPLAYLIST)

void HEX64_BCD( unsigned char* BCD, unsigned long long HEX )
{
	unsigned char i;

	if( HEX > 9999999999999999 )
	{
        memset(BCD, 0x00, 8);
	}
	else
	{
		for( i=0;i<8;i++ )
		{
			unsigned long long q = nd_div_u64_u32(HEX, 10u);
			unsigned char lo = (unsigned char)(HEX - q * 10u);
			HEX = q;
			q = nd_div_u64_u32(HEX, 10u);
			unsigned char hi = (unsigned char)(HEX - q * 10u);
			HEX = q;
			*BCD = (unsigned char)(lo | ((hi << 4) & 0xF0));
            BCD++;
		}
	}
}

static const uint32_t k_display_energy_bases[6] = {
    0x00100200, 0x00100400, 0x00200200,
    0x00200400, 0x00000200, 0x00000400,
};

static int display_energy_id_index(unsigned short idh)
{
    uint16_t off = (uint16_t)(idh - 0xC000u);
    if (((idh & 0x07FFu) != 0) || (off > 0x2800u)) return -1;
    return (int)(off >> 11);
}

static int display_energy_base_index(unsigned long oad)
{
    for (unsigned char i = 0; i < 6; i++) {
        if ((oad & 0xFFFFFF00ul) == k_display_energy_bases[i]) return i;
    }
    return -1;
}

static unsigned char display_energy_id_from_oad(unsigned long oad,
                                                unsigned short *id,
                                                unsigned char need_dot)
{
    int base = display_energy_base_index(oad);
    if (base < 0) return 0;
    if (need_dot && ((oad & 0xFFul) == 0
                     || (oad & 0xFFul) > (ND_TARIFF_MAX_FEES + 1))) {
        return 0;
    }
    unsigned char idl = (unsigned char)(oad & 0xFFul);
    if (idl > 0x0D) return 0;
    *id |= (unsigned short)((0xC000u + (unsigned short)(base << 11)) | idl);
    return 1;
}

unsigned char display_id_to_oad(unsigned short id, unsigned char *oad)
{
    unsigned char idmid,idl,len=0;
    unsigned long oad1,oad2;
    unsigned short idh;
    
    for(idh=0; idh<displaytablenum; idh++)
    {
        if(id == Display_List[idh].Id)
        {
            len = 5;
            oad[0] = Display_List[idh].oad[3];
            oad[1] = Display_List[idh].oad[2];
            oad[2] = Display_List[idh].oad[1];
            oad[3] = Display_List[idh].oad[0];
            *(oad+4) = Display_List[idh].Sequ;
            return len;
        }
    }
    oad1 = 0x50050200;//组合电能
    idh = id & 0xF800;
    idmid = (unsigned char)((id & 0x07F0) >> 4);
    idl = (unsigned char)(id & 0x000F);
    if(idl > 0x0D)  return 1;
    if(idmid > 0x18)    return 1;
    int base = display_energy_id_index(idh);
    if (base < 0) return 1;
    oad1 = oad1 + idmid;
    oad2 = k_display_energy_bases[base] + idl;
    if(idmid == 0)
    {
        memcpy(oad, (unsigned char*)&oad2, 4);
        *(oad+4) = 0;
        len = 5;
    }
    else
    {
        memcpy(oad, (unsigned char*)&oad1, 4);
        memcpy(oad+4, (unsigned char*)&oad2, 4);
        *(oad+8) = 0;
        len = 9;
    }
    return len;
}

unsigned short display_oad_to_id(unsigned char *oad, unsigned char *oad_son, unsigned char Sequ, unsigned char len)
{
    unsigned char idmid;
    unsigned short id = 0;
    unsigned long oad1,oad2;
    
    if(len == 4)
    {
        for(unsigned char i=0; i<displaytablenum; i++)
        {
            const unsigned char *o = Display_List[i].oad;
            if((oad[0] == o[3]) && (oad[1] == o[2]) && (oad[2] == o[1])
               && (oad[3] == o[0]) && (Sequ == Display_List[i].Sequ))
            {
                return Display_List[i].Id;
            }
        }
        if(Sequ > 0)    return 0;
        memcpy((unsigned char*)&oad2, (unsigned char*)oad, 4);
        if (!display_energy_id_from_oad(oad2, &id, 1)) return 0;
    }
    else if(len == 8)
    {
        memcpy((unsigned char*)&oad1, (unsigned char*)oad, 4);
        if(Sequ > 0)    return 0;
        if((oad1 & 0xffffff00) == 0x50050200)//月结算
        {
            idmid = (unsigned char)(oad1 & 0x000000ff);
            if((idmid > 0x18) || (idmid == 0))    return 0;
            id |= (((unsigned short)(idmid)) << 4);
            memcpy((unsigned char*)&oad2, (unsigned char*)oad_son, 4);
            if (!display_energy_id_from_oad(oad2, &id, 0)) return 0;
        }
    }
    return id;
}

//0-F显示表格
const unsigned char  NumSeg[16] = 
{
	DS_Chr_0, DS_Chr_1, DS_Chr_2, DS_Chr_3,
	DS_Chr_4, DS_Chr_5, DS_Chr_6, DS_Chr_7,
	DS_Chr_8, DS_Chr_9, DS_Chr_A, DS_Chr_B,
	DS_Chr_C, DS_Chr_D, DS_Chr_E, DS_Chr_F
};

void ClearLCD(void)
{
	memset(Lcdcon, 0x00, MaxLcd);
}

static __attribute__((noinline)) uint16_t display_page_read(void *port, uint32_t offset)
{
    uint32_t index = ((uint32_t)RES_DEV_EEPROM << 24)
                     + ((uint32_t)mbase_block_parameter << 16) + offset;
    uint16_t pageid = 0;
    nd_get_index_port(port, index, (uint8_t *)&pageid, 2);
    return (pageid == 0xFFFF) ? 0xA001 : pageid;
}

static void display_bit(uint8_t *reg, uint8_t mask, int on)
{
    if (on) *reg |= mask;
    else *reg &= (uint8_t)~mask;
}

static const void *display_ram_field(struct mbase_control_block_t *m,
                                     unsigned short id)
{
    switch (id)
    {
        case 0xA003: return &nd_mbase_voltage_ac(m);
        case 0xA006: return &nd_mbase_current_l(m);
        case 0xA009: return &nd_mbase_current_n(m);
        case 0xA00A:
        case 0xA00B: return &nd_mbase_active_power(m);
        case 0xA012:
        case 0xA013: return &nd_mbase_power_factor(m);
        default: return NULL;
    }
}

static __attribute__((noinline)) uint8_t *display_lcd(void)
{
    return Lcdcon;
}

static __attribute__((noinline)) uint8_t *display_disp_flag(void)
{
    return &Flag.Disp;
}

//送显示数据
static const uint8_t k_lcd_src[143] = {
    0x42u, 0x46u, 0x45u, 0x41u, 0x44u, 0x40u, 0x67u, 0x66u, 0x18u, 0x19u, 0x1Au, 0x1Bu,
    0x60u, 0x61u, 0x62u, 0x63u, 0x64u, 0x65u, 0x6Du, 0x6Eu, 0x24u, 0x25u, 0x26u, 0x6Fu,
    0x6Bu, 0x6Cu, 0x20u, 0x21u, 0x22u, 0x23u, 0x4Au, 0x4Eu, 0x4Du, 0x49u, 0x4Cu, 0x48u,
    0x9Du, 0x9Eu, 0x9Fu, 0x90u, 0x91u, 0x92u, 0x93u, 0x04u, 0x05u, 0x06u, 0x94u, 0x95u,
    0x96u, 0x00u, 0x01u, 0x02u, 0x03u, 0x97u, 0x43u, 0x0Cu, 0x0Du, 0x0Eu, 0x88u, 0x89u,
    0x8Au, 0x08u, 0x09u, 0x0Au, 0x0Bu, 0x8Bu, 0x8Cu, 0x14u, 0x15u, 0x16u, 0x8Du, 0x8Eu,
    0x8Fu, 0x10u, 0x11u, 0x12u, 0x13u, 0x80u, 0x81u, 0x1Cu, 0x1Du, 0x1Eu, 0x82u, 0x4Bu,
    0x83u, 0x2Cu, 0x2Du, 0x2Eu, 0x84u, 0x85u, 0x86u, 0x28u, 0x29u, 0x2Au, 0x2Bu, 0x34u,
    0x35u, 0x36u, 0x87u, 0x78u, 0x79u, 0x30u, 0x31u, 0x32u, 0x33u, 0x7Au, 0x7Bu, 0x7Cu,
    0x3Cu, 0x3Eu, 0x7Du, 0x54u, 0x56u, 0x38u, 0x3Du, 0x3Bu, 0x50u, 0x55u, 0x53u, 0x7Eu,
    0x39u, 0x3Au, 0x7Fu, 0x51u, 0x52u, 0x70u, 0x71u, 0x72u, 0x73u, 0x74u, 0x75u, 0x76u,
    0x77u, 0x68u, 0x5Cu, 0x5Du, 0x5Eu, 0x69u, 0x6Au, 0x58u, 0x59u, 0x5Au, 0x5Bu,
};
typedef struct { uint8_t word; uint8_t start; uint8_t count; uint8_t dst; } lcd_map_group_t;
static const lcd_map_group_t k_lcd_groups[11] = {
    {  0u,   0u, 12u, 0x10u },
    {  2u,  12u, 24u, 0x00u },
    { 10u,  36u, 17u, 0x01u },
    { 11u,  53u,  6u, 0x18u },
    { 12u,  59u, 12u, 0x00u },
    { 13u,  71u, 18u, 0x08u },
    { 14u,  89u, 12u, 0x00u },
    { 15u, 101u, 12u, 0x00u },
    { 16u, 113u, 12u, 0x10u },
    { 17u, 125u,  6u, 0x00u },
    { 18u, 131u, 12u, 0x10u },
};

void Send_DisplayData(void *instance, void *pipeline)
{
    uint8_t *lcd = display_lcd();
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if(nd_mbase_Page_ID(m) == 0xFFFF)
    {
        memset(Lcdcon, 0xFF, MaxLcd);
    }
    for (uint8_t g = 0; g < sizeof(k_lcd_groups) / sizeof(k_lcd_groups[0]); g++) {
        const lcd_map_group_t *group = &k_lcd_groups[g];
        uint32_t word = 0;
        uint8_t dst = group->dst;
        for (uint8_t i = 0; i < group->count; i++) {
            uint8_t src = k_lcd_src[group->start + i];
            if (lcd[src >> 3] & (1u << (src & 7u))) {
                word |= (uint32_t)1u << dst;
            }
            dst += ((dst & 7u) == 5u) ? 3u : 1u;
        }
        LCD->FB[group->word] = word;
    }
}	
/***********************************************************************/
/*  函数名称：AllDisplayLCD                                            */
/*  函数功能：液晶全屏显示                                             */
/***********************************************************************/
void AllDisplayLCD(void *instance, void *pipeline)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);

    nd_backlight_set(stategrid_backlight_port(instance), 1);
    uint8_t dis_time = nd_mbase_lcd_poweron_all_dis_time(m);
    nd_mbase_AutoInv(m) = ((dis_time > 30) || (dis_time == 0)) ? 5 : dis_time;
    nd_mbase_AutoPtr(m) = 0xFF;
    nd_mbase_Page_ID(m) = 0xFFFF;
    
    nd_mbase_KeyPtr(m) = 0;
    nd_mbase_KeyInv(m) = 0;
    nd_mbase_Key(m) = 0;
    
    Send_DisplayData(instance, pipeline);
    
}

/***********************************************************************/
/*  函数名称：Key_Display                                              */
/*  函数功能：获取按键显的显示项ID                                     */
/***********************************************************************/
void Key_Display(void *instance, void *pipeline, uint8_t ctr)
{
    uint8_t *dispflag = display_disp_flag();
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    
    if(ctr == MSG_PAGE_KEY_UP)    //按键
    {
        Flag.Run |= F_Disp;
        if( *display_power_state(instance) == AC_POWER_ON )
        {
            nd_mbase_BackLightTmr(m) = nd_mbase_backlight_key_time(m);//按键时,背光点亮
            nd_backlight_set(stategrid_backlight_port(instance), 1);
        }
        else
        {
            if(ANA_GetStatus(ANA_STATUS_COMP1) == 0)
            {
                nd_mbase_Key(m) &= ~F_KeyAwake;
                (*dispflag) |= (F_DispPause+F_DispStop+F_DispOff);
                return;
            }
            (*dispflag) &= ~F_DispStop;
            if( ((nd_mbase_Key(m) & F_KeyAwake) == 0))// && ((*dispflag) & F_DispOff) )
            {
                (*dispflag) &= ~F_DispPause;
                nd_mbase_Key(m) |= F_KeyAwake;
                (*dispflag) &= ~F_DispOff;
                nd_mbase_AutoPtr(m) = 0xFF;
                nd_mbase_AutoInv(m) = 0;
                lcd_init(AC_POWER_ON);
                return;
            }
        }

        if( (nd_mbase_Key(m) & F_KeyDispay) == 0 )
        {
            nd_mbase_Key(m) |= F_KeyDispay;
            nd_mbase_KeyPtr(m) = 0xFF;
        }

        uint8_t num = nd_mbase_lcd_keydis_list_num(m);
        if(num > 0)
        {
            if( nd_mbase_KeyPtr(m) >= (num-1) )
                nd_mbase_KeyPtr(m) = 0;
            else
                nd_mbase_KeyPtr(m)++;
        }
        else
        {
            nd_mbase_KeyPtr(m) = 0;
        }
        
        nd_mbase_Page_ID(m) = display_page_read(port,
            KeyDisplayList + nd_mbase_KeyPtr(m));
        
        if( *display_power_state(instance) == AC_POWER_ON )
        {
            uint16_t keep = nd_mbase_lcd_keydis_keep_sec(m);
            nd_mbase_KeyInv(m) = (keep == 0) ? 5 : keep;
        }
        else
            nd_mbase_KeyInv(m) = nd_mbase_lcd_nopower_key_keep_sec(m) + 1;
    }
    
    if( (nd_mbase_Key(m) & F_KeyDispay) && (nd_mbase_KeyInv(m) == 0) )//退出键显
	{
		nd_mbase_Key(m) &= ~F_KeyDispay;
		nd_mbase_AutoPtr(m) = 0xFF;
		if( *display_power_state(instance) != AC_POWER_ON )//按键显示结束后,进入掉电暂显
		{
			(*dispflag) |= (F_DispPause+F_DispStop+F_DispOff);
            nd_mbase_Key(m) &= ~F_KeyAwake;
		}
	}
}

/***********************************************************************/
/*  函数名称：Get_DisplayPage                                          */
/*  函数功能：获取轮显的显示项ID                                       */
/***********************************************************************/
void Get_DisplayPage(void *instance, void *pipeline)
{
    uint8_t *dispflag = display_disp_flag();
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
      
	if( (nd_mbase_Key(m) & F_KeyDispay) == 0 )//轮显
	{
		if( nd_mbase_AutoInv(m) == 0 )
		{
            uint8_t num = nd_mbase_lcd_autodis_list_num(m);
            if( (*display_power_state(instance) != AC_POWER_ON) && ((nd_mbase_AutoPtr(m) == (num-1))) )//自动循环显示一遍后，进入掉电暂显
			{
                memset((uint8_t *)&nd_mbase_AutoPtr(m), 0x00, 10);
                nd_mbase_Key(m) &= ~F_KeyAwake;
				(*dispflag) |= (F_DispPause+F_DispStop+F_DispOff);
				return;
			}
			//获取轮显显示时间
            uint16_t keep = nd_mbase_lcd_autodis_keep_sec(m);
			if( (keep < 0x05) || (keep > 0x20) )
				keep = 5;
            nd_mbase_AutoInv(m) = keep;
            
			//获取轮显显示屏数
            uint8_t ptr = nd_mbase_AutoPtr(m);
			if( num > 0 )
            {            
                if( ptr >= (num-1) )
                    ptr = 0;
                else
                    ptr++;
            }
            else
            {
                ptr = 0;
            }
            nd_mbase_AutoPtr(m) = ptr;
            
            nd_mbase_Page_ID(m) = display_page_read(port,
                AutoDisplayList + ptr);
		}
	}
}
/***********************************************************************/
/*  函数名称：DispNum                                                  */
/*  函数功能：显示BCD数字                                              */
/*  输入参数：Addr：显示数据地址                                       */
/*            Lenth：数据长度                                          */
/***********************************************************************/
void DispNum( unsigned char* Addr, unsigned char Lenth )
{
	unsigned char i=7;
    uint8_t *lcd = display_lcd();

	if( Lenth >= 5 ) return;
	while( Lenth > 0 )
	{
		lcd[i] = NumSeg[*Addr & 0x0F];
		if(i>0) i--;
		lcd[i] = NumSeg[((*Addr)>>4) & 0x0F];
		if(i>0) i--;
		Addr++;
		Lenth--;
	}
}

//电能小数尾数及借位处理
void display_energy_pro(void *instance, void *pipeline, uint8_t *data, uint8_t id)
{
    static const uint16_t k_energy_div[4] = { 10000u, 1000u, 100u, 10u };
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t borrownum = 0;
    long long energy_p;
    
    nd_mbase_disp_borrow(m) = 0;
    
    uint8_t EnergyDot = nd_mbase_energy_point(m);
    
    mem_swap_cpy((uint8_t*)&energy_p, data, 8);

    if (EnergyDot != 4)
    {
        uint32_t div = (EnergyDot < 4) ? k_energy_div[EnergyDot] : 100u;
        energy_p = nd_div_s64_u32(energy_p, div);
    }
    
    const long long p_max = 99999999;
    
    for (uint8_t i=0; i<EnergyDot; i++)
    {
        if ((energy_p > p_max) || (energy_p < -p_max))
        {
            energy_p = nd_div_s64_u32(energy_p, 10u);
            borrownum++;
        }
        else
        {
            break;
        }
    }
    
    if (borrownum > 0)
    {
        nd_mbase_disp_borrow(m) = borrownum;
    }
    
    mem_swap_cpy(data, (uint8_t*)&energy_p, 4);
}

/***********************************************************************/
/*  函数名称：GetDispAddrInfo                                          */
/*  函数功能：根据给定的ID，找出其对应的数据地址和信息                 */
/*  输入参数：ID:显示ID                                                */
/*            Addr：数据地址                                           */
/*            Info：数据信息                                           */
/*  输出参数：0为ID存在，1为ID不存在                                   */
/***********************************************************************/
unsigned long GetDispAddrInfo( void *instance, void *pipeline, unsigned short ID, unsigned char* data, unsigned long Info, unsigned char* SignBuf )
{
	unsigned char D1,D2,D3,len=0;
    unsigned long temp=0;
    nd_display_energy_dir_t direction;
    const nd_display_data_port_t *port = display_data(instance);

    D2 = (ID & 0x07F0)>>4;
    if(D2 > 0x18)   return 1;
    D3 = (ID & 0x000F);
    if(D3 > 0x0D)   return 1;    
    
    D1 = (ID & 0xF000)>>8;
    temp = DispData_BCD + 4;
    if(D2 == 0x00)    //当前
    {
        *SignBuf = Sign_dangqian;//当前
        *(SignBuf+1) = Sign_Null;
    }
    else
    {
        *SignBuf = D2;
        *(SignBuf+1) = Sign_shangyue;
    }
    *(SignBuf+2) = Sign_kWh;//注意：Sign_dot2一定要在Sign_kWh之后的寄存器
    *(SignBuf+3) = Sign_dot2;
    *(SignBuf+4) = Sign_dianliang;
    *(SignBuf+5) = Sign_Null;
    *(SignBuf+6) = Sign_Null;
    *(SignBuf+7) = Sign_Null;
    switch( D1 )
    {
        case 0xC0://正向
            temp |= DispData_HEX;
            *(SignBuf+5) = Sign_Zhengxiang;//正向
            direction = ND_DISPLAY_ENERGY_FORWARD;
            break;
        case 0xD0://反向
            temp |= DispData_HEX;
            *(SignBuf+5) = Sign_Fanxiang;//反向
            direction = ND_DISPLAY_ENERGY_REVERSE;
            break;
        case 0xE0://组合
            temp |= DispData_Sign+DispData_HEX;//组合有功电量最高位是符号位
            *(SignBuf+5) = Sign_Zuhe;//组合
            direction = ND_DISPLAY_ENERGY_COMBINED;
            break;
        default:
            return 1;
            break;
    }
    if(D2 == 0x00)//当前
    {
        port->energy(instance, direction, D3, data);
        ndv_move_buffer(data+1, data, 8);
    }
    else
    {   
        len = (unsigned char)port->settlement(instance, direction, D3, D2,
                                               data, 20);
        if(len == 10)   //电量10字节
        {
            ndv_move_buffer(data+2, data, 8);   //历史电量返回成功01+TAG+8字节数据
        }
        else
        {
            memset(data, 0x00, 8);
        }
    }
    
    display_energy_pro(instance, pipeline, data, D1); //电能小数尾数处理，借位处理
    
    *(SignBuf+6) = Sign_FeiLvNum;//T1~T12
	return temp;
}

/***********************************************************************/
/*  函数名称：Display_Meter                                            */
/*  函数功能：显示电表相关指示信息                                     */
/***********************************************************************/
void Display_Meter(void *instance, void *pipeline)
{
    uint8_t *dispflag = display_disp_flag();
    uint8_t *lcd = display_lcd();
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint16_t pageid = nd_mbase_Page_ID(m);
	if( pageid == 0xFFFF ) return;//当前全屏显，则返回
	
    if( nd_mbase_key_state(m) == true )   //秘钥状态，小房子显示	
        lcd[18] |= DS_Chr_Lab;  
    if(( nd_mbase_mac_suspend_state(m) == true ) || (nd_mbase_password_err_cnt(m) >= 3))   //MAC锁
        lcd[17] |= DS_Chr_Lock;      
	
	if( *display_power_state(instance) == AC_POWER_ON )
	{
		if( nd_mbase_infrared_auth_timeout(m) > 0 )//红外认证有效
            lcd[17] |= DS_Chr_KeyProgram;
		//通讯指示
		if( nd_mbase_commdisp_ir485(m) > 0 ) 
		{
			lcd[18] |= DS_Chr_Comm;
		}
		
		if( nd_mbase_commdisp_plc(m) > 0 ) 
		{
			lcd[19] |= DS_Chr_CommPLC;
		}

        if( nd_mbase_power_dir(m) == true )  //电流反向
        {
            lcd[18] |= DS_Chr_Reverse;
            if((pageid == 0xA006) || (pageid == 0xA00A) || (pageid == 0xA00B) 
              || (pageid == 0xA012) || (pageid == 0xA013)) 
            {
                lcd[12] |= DS_Chr_Xiang;
				lcd[16] |= DS_Chr_Fan;
            }
        }
        if(nd_mbase_current_n(m) < 0)
        {
            if(pageid == 0xA009)
            {
                lcd[12] |= DS_Chr_Xiang;
				lcd[16] |= DS_Chr_Fan;
            }
        }
                
		if(nd_mbase_RtcBat_UnderV_state(m) == true)//电池欠压指示
            lcd[18] |= DS_Chr_Bat;

        int secondary;
        if( nd_mbase_lcd_12_mean(m) == true )
            secondary = (nd_mbase_TouPriceTable(m) == true);
        else
            secondary = (nd_mbase_Disp12(m) == 1);
        lcd[15] |= DS_Chr_TouTable1;
        if (secondary) lcd[14] |= DS_Chr_TouTable2;

		//分时费率指示
        lcd[14] |= DS_Chr_T;
        uint8_t tou = nd_mbase_TOUNo(m);
        if(tou < 10)    lcd[11] |= NumSeg[tou];
        else
        {
            lcd[13] |= DS_Chr_L18;
            lcd[11] |= NumSeg[tou-10];
        }
                    
		//闪烁
        uint8_t sta = nd_mbase_sta(m);
        int alarm = (nd_mbase_alarmmin(m) > 0) || (nd_mbase_imaxmin(m) > 0);
        int on = ((*dispflag) & F_DispFlash) == 0;
        if (sta & F_RemoteAlarm)
            display_bit(&lcd[12], DS_Chr_GouDian, on);
        if (alarm)
            display_bit(&lcd[13], DS_Chr_LaZha, on);
        if (nd_mbase_factor_mode(m) == true)
            display_bit(&lcd[17], DS_Chr_KeyProgram, on);
        (*dispflag) ^= F_DispFlash;

		if(((sta & F_RemoteRelayOff) || (sta & F_RemoteGaoJing0) || (sta & F_RemoteGaoJing1))
           && ((sta & F_RemoteRelayOn) != F_RemoteRelayOn))    //拉闸
        {
            if(!alarm) lcd[13] |= DS_Chr_LaZha;
        }
        else
        {
            lcd[13] &= ~DS_Chr_LaZha;
        }
	}
} 

/***********************************************************************/
/*  函数名称：Disp_Value                                               */
/*  函数功能：显示数值                                                 */
/*  输入参数：Addr：数据地址                                           */
/*            Info：数据信息                                           */
/***********************************************************************/
void Disp_Value( unsigned short id, unsigned char *data, unsigned int Info )
{
    uint8_t *lcd = display_lcd();
	unsigned char Len,i;
	unsigned long long Tmp=0;  long long sign_Tmp64=0; int32_t tmp32 = 0;
	unsigned char Sign = 0;
	Len = (unsigned char)(Info & DispDataLen);
//	MemType = (unsigned char)((Info>>6) & MEMVALUE);
	
    switch(id)
    {
        case 0xA001://日期
        case 0xA002://时间
            for(i=0;i<3;i++)    Buffer[i] = BYTE_BCD(*(data+i));
            break;
        case 0xB001://表地址高4位
        case 0xB003://表号高4位
        case 0xB005://客户号高4位
            mem_swap_cpy( (unsigned char*)&Buffer, (unsigned char*)(data+2), 2 );
            break;
        case 0xB002://表地址低8位
        case 0xB004://表号低8位
        case 0xB006://客户号低8位
            mem_swap_cpy( (unsigned char*)&Buffer, (unsigned char*)(data+2+2), 4 );
            break;
        case 0xB007://脉冲常数
            memcpy( (unsigned char*)&Buffer, (unsigned char*)(data+1), 4 );
            break;
        case 0xA012:
        case 0xA013:
        case 0xA00B:
        case 0xA00A:
        case 0xA009:
        case 0xA006:
        case 0xA003:
            mem_swap_cpy( (unsigned char*)Buffer, (unsigned char*)data, Len );
            break;
        default:
            memcpy( (unsigned char*)Buffer, (unsigned char*)data, Len );
            break;
        
    }


    if( Info & DispData_HEX )
	{
        if(((id & 0xF000) == 0xE000) && (Info & DispData_Sign))// 组合有功电能 //三相 组合无功
        {
            //if(data[0]&0x80)
            {
                sign_Tmp64 = (int64_t)buf_to_uint32_msb(data);
                HEX_BCD_Signed((int32_t)sign_Tmp64 , Buffer , 4);
                Buffer[3] &=~ 0x80;
            }
            if(data[0]&0x80)
                lcd[19] |= DS_Chr_Fu;
        } 
        else
        {
            mem_swap_cpy( (unsigned char*)&Tmp, (unsigned char*)Buffer, Len );
            HEX64_BCD( Buffer, Tmp );
        }
	}
	else
	{
/*		if(( Info & DispData_Sign ) && ( ((nd_mbase_Page_ID(nd_mb_mbase(instance)) & 0xFFFF0000) == 0x00000000)
		||((nd_mbase_Page_ID(nd_mb_mbase(instance)) & 0xFFFF0000) == 0x000B0000)||((nd_mbase_Page_ID(nd_mb_mbase(instance)) & 0xFFFF0000) == 0x000C0000)) )
		{
		  	if( Buffer[Len-1] & 0x80 )
			{
				Buffer[Len-1] &= 0x7f;
				lcd[19] |= DS_Chr_Fu;
			}	     		
		}*/
	}
 	DispNum( Buffer, Len );
	if( 0x5A == Sign )
	{
		for(Sign=0;Sign<5;Sign++)
		{
			if(lcd[Sign] != NumSeg[0])
				break;
		}
		if(Sign == 0)
			lcd[19] |= DS_Chr_Fu;
		else
			lcd[Sign-1] = DS_Chr__;
	}
}

/***********************************************************************/
/*  函数名称：ZeroDark                                                 */
/*  函数功能：高位0不显示                                              */
/*  输入参数：i：最多不显示的个数                                      */
/***********************************************************************/
void ZeroDark( unsigned char i )
{
    uint8_t *lcd = display_lcd();
	unsigned char j;

	for( j=0;j<i;j++)
	{
		if( (lcd[j] == NumSeg[0]) || (lcd[j] == 0) )
			lcd[j] = 0;
		else
			break;
	}
} 
/***********************************************************************/
/*  函数名称：Disp_Char                                                */
/*  函数功能：显示字符和单位                                           */
/*  输入参数：i：显示项在显示表格里对应的位置                          */
/***********************************************************************/
void Disp_Char( void *instance, void *pipeline, unsigned char* SignBuf )
{
    uint8_t *lcd = display_lcd();
	unsigned char j,EnergyDot = 2, PowerDot = 4,i=0;
	unsigned char ID1L;
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    
    EnergyDot = nd_mbase_energy_point(m);
    PowerDot = nd_mbase_power_point(m);
    
    uint8_t borrow = nd_mbase_disp_borrow(m);
    if(borrow != 0)   //借位
    {
        if(EnergyDot >= borrow)
            EnergyDot = EnergyDot - borrow;
    }
    
	ID1L = (unsigned char)(nd_mbase_Page_ID(m) & 0x000F);
    if(ID1L >= 1)    ID1L = ID1L - 1;
    
    for( j=0;j<9;j++ )
    {
        unsigned char sign = *SignBuf;
        switch( sign )
        {
        case Sign_kWh:
            lcd[14] |= DS_Chr_kW;
            lcd[13] |= DS_Chr_h;
            if( EnergyDot <= 4 )
            {
                if( EnergyDot == 0 )
                {
                    *(SignBuf+1) = 0;
                    ZeroDark(7);
                }
                else
                    *(SignBuf+1) = Sign_dot1 + (EnergyDot-1);
            }
            break;
        case Sign_kW:
            lcd[14] |= DS_Chr_kW;
            if( PowerDot <= 3 )
            {
                memset( Buffer, NumSeg[0], 8 );
                memcpy( (unsigned char*)&Buffer[6-PowerDot], (unsigned char*)&lcd[2], 2+PowerDot );
                memcpy( lcd, Buffer, 8 );
                if( PowerDot == 0 )
                {
                    *(SignBuf+1) = 0;
                    ZeroDark(7);
                }
                else
                    *(SignBuf+1) = Sign_dot1 + (PowerDot-1);
            }
            break;
        case Sign_time:
            lcd[16] |= DS_Chr_Dot22;
            lcd[12] |= DS_Chr_Dot42;
            /* fall through */
        case Sign_date:
            lcd[15] |= DS_Chr_Dot2;
            lcd[12] |= DS_Chr_Dot4;
            break;
        case Sign_FeiLvNum:
            if(ID1L >= 10)
            {
                ID1L = ID1L - 10;
                lcd[13] |= DS_Chr_P2;
                lcd[9] |= NumSeg[ID1L&0x0F];
                lcd[13] |= DS_Chr_FeiLv;
            }
            else if(ID1L == 0)
                lcd[12] |= DS_Chr_Zong;
            else
            {
                lcd[9] |= NumSeg[ID1L];
                lcd[13] |= DS_Chr_FeiLv;
            }
            break;
        case Sign_10: case Sign_11: case Sign_12: case Sign_13:
        case Sign_14: case Sign_15: case Sign_16: case Sign_17:
        case Sign_18:
            lcd[18] |= DS_Chr_P0;
            sign -= 10;
            *SignBuf = sign;
            /* fall through */
        case Sign_1: case Sign_2: case Sign_3: case Sign_4:
        case Sign_5: case Sign_6: case Sign_7: case Sign_8:
        case Sign_9:
            lcd[8] |= NumSeg[sign];
            break;
        default: {
            static const struct { uint8_t sign; uint8_t i1; uint8_t m1; uint8_t i2; uint8_t m2; } k_simple[] = {
                { Sign_dot1, 15, DS_Chr_Dot1, 0, 0 },
                { Sign_dot2, 15, DS_Chr_Dot2, 0, 0 },
                { Sign_dot3, 16, DS_Chr_Dot3, 0, 0 },
                { Sign_dot4, 12, DS_Chr_Dot4, 0, 0 },
                { Sign_dangqian, 18, DS_Chr_DangQian, 0, 0 },
                { Sign_shangyue, 18, DS_Chr_Shang, 17, DS_Chr_Yue },
                { Sign_dangqianyue, 18, DS_Chr_DangQian, 17, DS_Chr_Yue },
                { Sign_yue, 17, DS_Chr_Yue, 0, 0 },
                { Sign_changshu, 14, DS_Chr_ChangShu, 0, 0 },
                { Sign_yong, 17, DS_Chr_Yong, 0, 0 },
                { Sign_shi, 13, DS_Chr_Shi, 0, 0 },
                { Sign_jian2, 16, DS_Chr_Jian, 0, 0 },
                { Sign_duan, 16, DS_Chr_Duan, 0, 0 },
                { Sign_biaohao, 15, DS_Chr_Biao, 14, DS_Chr_Hao },
                { Sign_huhao, 13, DS_Chr_Hu, 14, DS_Chr_Hao },
                { Sign_Dianya, 14, DS_Chr_UV, 0, 0 },
                { Sign_Dianliu, 19, DS_Chr_Lline, 14, DS_Chr_IA },
                { Sign_Gonglvyinsu, 14, DS_Chr_COS, 0, 0 },
                { Sign_Linxiandianliu, 18, DS_Chr_Nline, 14, DS_Chr_IA },
                { Sign_Linxian, 18, DS_Chr_Nline, 0, 0 },
                { Sign_HuoXian, 19, DS_Chr_Lline, 0, 0 },
                { Sign_Zhengxiang, 12, DS_Chr_Xiang, 17, DS_Chr_Zheng },
                { Sign_Fanxiang, 12, DS_Chr_Xiang, 16, DS_Chr_Fan },
                { Sign_doubledot, 16, DS_Chr_Dot22, 12, DS_Chr_Dot42 },
                { Sign_Jiesuanri, 15, DS_Chr_Dot2, 0, 0 },
                { Sign_dianliang, 16, DS_Chr_Dian, 12, DS_Chr_Liang },
                { Sign_jieti, 17, DS_Chr_JieTi, 0, 0 },
            };
            if(sign >= Sign_dot1 && sign <= Sign_dot4)
                ZeroDark((unsigned char)(Sign_dot4 - sign + 3));
            else if(sign == Sign_changshu) ZeroDark(4);
            for (unsigned char k = 0; k < sizeof(k_simple)/sizeof(k_simple[0]); k++)
            {
                if (k_simple[k].sign != sign) continue;
                lcd[k_simple[k].i1] |= k_simple[k].m1;
                if (k_simple[k].i2 != 0)
                    lcd[k_simple[k].i2] |= k_simple[k].m2;
                break;
            }
            break;
        }
        }
        SignBuf++;
    }
}
/***********************************************************************/
void Display_Page(void *instance, void *pipeline)
{
    unsigned char i,buf[40]={0,},Len=0,temp[7];
	unsigned char source;
	unsigned long Info1;
	unsigned char SignBuf[9];
    signed long value=0;
    uint16_t year = 0;
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint16_t pageid = nd_mbase_Page_ID(m);
    SignBuf[8] = Sign_Null;
    
    //nd_mbase_Page_ID(nd_mb_mbase(instance)) = 0xA002;
    
	if( pageid == 0xFFFF ) return;//当前全屏显,则返回
    Info1 = GetDispAddrInfo( instance, pipeline, pageid, buf, 0, SignBuf);
    if(Info1 == 1)
    {
        for( i=0;i<DisplayTabNum;i++ )
        {
            if(pageid == DisplayTab[i].Id) 
                break;
        }
        if( i >= DisplayTabNum )//如果显示项在表格里不存在,则显示第一项内容
            i = 0;
        source = DisplayTab[i].Source;
        Info1 = DisplayTab[i].Info;
        Len = (unsigned char)(Info1 & DispDataLen);
        if((Info1 & DispData_E2PROM) == DispData_E2PROM)
        {
            display_data(instance)->identity(instance,
                                             (nd_display_identity_t)source,
                                             buf);
        }   
        else if((Info1 & DispData_RAM) == DispData_RAM)
        {
            if((DisplayTab[i].Id == 0xA001) || (DisplayTab[i].Id == 0xA002))
            {
                rtc_get_from_tm(instance, temp);
                if(DisplayTab[i].Id == 0xA001)
                {
                    ((unsigned char *)&year)[0] = temp[5];
                    ((unsigned char *)&year)[1] = temp[6];
                    buf[0] = (temp[3]);
                    buf[1] = (temp[4]);
                    buf[2] = (year-2000);
                }
                else
                {
                    buf[0] = (temp[0]);
                    buf[1] = (temp[1]);
                    buf[2] = (temp[2]);
                }
            }
            else
            {
                const void *addr = display_ram_field(m, DisplayTab[i].Id);
                if((Info1 & DispData_Sign) == DispData_Sign)
                {
                    memcpy((unsigned char*)&value, addr, 4);
                    if(value<0)
                    {
                        value = ~value + 1;
                    }
                    memcpy(buf, (unsigned char*)&value, Len);
                }
                else
                    memcpy(buf, addr, Len);
            }
        }
        memcpy( SignBuf, (unsigned char*)DisplayTab[i].Sign, 9 );
    }
	//清屏
	ClearLCD();
	//显示数据
	Disp_Value( pageid, buf, Info1 );
	//显示字符和单位
	Disp_Char( instance, pipeline, SignBuf );
}

/***********************************************************************/
/*  函数名称：Display                                                  */
/*  函数功能：液晶显示                                                 */
/***********************************************************************/
void Display(void *instance, void *pipeline)
{
    uint8_t *dispflag = display_disp_flag();
    
    if(*display_power_state(instance) != AC_POWER_ON)
    {
        if(ANA_GetStatus(ANA_STATUS_COMP1)==0)
        {
            struct mbase_control_block_t *m = nd_mb_mbase(instance);
            memset((uint8_t *)&nd_mbase_AutoPtr(m), 0x00, 10);
            nd_mbase_Key(m) &= ~F_KeyAwake;
            (*dispflag) |= (F_DispPause+F_DispStop+F_DispOff);
            return;
        }
    }
	//获取显示项ID
    //if(*display_power_state(instance) == AC_POWER_ON)
    {
        Get_DisplayPage(instance,  pipeline);
    }
	//获取显示项内容
	Display_Page( instance,  pipeline);
	//显示电表指示信息
	Display_Meter(instance,  pipeline);
	//送显示内容
	Send_DisplayData(instance,  pipeline);
#ifdef ND_FIRMWARE_SIM
	nd_sim_lcd_snapshot();
#endif
}



