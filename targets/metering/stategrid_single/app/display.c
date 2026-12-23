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
    0x00000200, 0x00000400, 0x00100200,
    0x00100400, 0x00200200, 0x00200400,
};
static const uint16_t k_display_energy_ids[6] = {
    0xE000, 0xE800, 0xC000, 0xC800, 0xD000, 0xD800,
};

static int display_energy_id_index(unsigned short idh)
{
    for (unsigned char i = 0; i < 6; i++) {
        if (k_display_energy_ids[i] == idh) return i;
    }
    return -1;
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
    *id |= (unsigned short)(k_display_energy_ids[base] | idl);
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
            mem_swap_cpy(oad, (unsigned char *)&Display_List[idh].oad, 4);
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
    unsigned char i,idmid;
    unsigned short id = 0;
    unsigned long oad1,oad2,temp=0;
    
    if(len == 4)
    {
        for(i=0; i<displaytablenum; i++)
        {
            mem_swap_cpy((unsigned char*)&temp, (unsigned char*)&Display_List[i].oad[0], 4);
            if(( mem_compare( (unsigned char*)&temp, (unsigned char*)oad, 4 ) == 0 ) && (Sequ == Display_List[i].Sequ))
            {
                id = Display_List[i].Id;
                return id;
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
	unsigned char i;

	for( i=0;i<MaxLcd;i++ ) Lcdcon[i] = 0x00;
}

//送显示数据
static const uint16_t k_lcd_map[143] = {
    0x1042u, 0x1146u, 0x1245u, 0x1341u, 0x1444u, 0x1540u, 0x1867u, 0x1966u, 0x1A18u, 0x1B19u,
    0x1C1Au, 0x1D1Bu, 0x0060u, 0x0161u, 0x0262u, 0x0363u, 0x0464u, 0x0565u, 0x086Du, 0x096Eu,
    0x0A24u, 0x0B25u, 0x0C26u, 0x0D6Fu, 0x106Bu, 0x116Cu, 0x1220u, 0x1321u, 0x1422u, 0x1523u,
    0x184Au, 0x194Eu, 0x1A4Du, 0x1B49u, 0x1C4Cu, 0x1D48u, 0x019Du, 0x029Eu, 0x039Fu, 0x0490u,
    0x0591u, 0x0892u, 0x0993u, 0x0A04u, 0x0B05u, 0x0C06u, 0x0D94u, 0x1095u, 0x1196u, 0x1200u,
    0x1301u, 0x1402u, 0x1503u, 0x1897u, 0x1943u, 0x1A0Cu, 0x1B0Du, 0x1C0Eu, 0x1D88u, 0x0089u,
    0x018Au, 0x0208u, 0x0309u, 0x040Au, 0x050Bu, 0x088Bu, 0x098Cu, 0x0A14u, 0x0B15u, 0x0C16u,
    0x0D8Du, 0x088Eu, 0x098Fu, 0x0A10u, 0x0B11u, 0x0C12u, 0x0D13u, 0x1080u, 0x1181u, 0x121Cu,
    0x131Du, 0x141Eu, 0x1582u, 0x184Bu, 0x1983u, 0x1A2Cu, 0x1B2Du, 0x1C2Eu, 0x1D84u, 0x0085u,
    0x0186u, 0x0228u, 0x0329u, 0x042Au, 0x052Bu, 0x0834u, 0x0935u, 0x0A36u, 0x0B87u, 0x0C78u,
    0x0D79u, 0x0030u, 0x0131u, 0x0232u, 0x0333u, 0x047Au, 0x057Bu, 0x087Cu, 0x093Cu, 0x0A3Eu,
    0x0B7Du, 0x0C54u, 0x0D56u, 0x1038u, 0x113Du, 0x123Bu, 0x1350u, 0x1455u, 0x1553u, 0x187Eu,
    0x1939u, 0x1A3Au, 0x1B7Fu, 0x1C51u, 0x1D52u, 0x0070u, 0x0171u, 0x0272u, 0x0373u, 0x0474u,
    0x0575u, 0x1076u, 0x1177u, 0x1268u, 0x135Cu, 0x145Du, 0x155Eu, 0x1869u, 0x196Au, 0x1A58u,
    0x1B59u, 0x1C5Au, 0x1D5Bu,
};
typedef struct { uint8_t word; uint8_t start; uint8_t count; } lcd_map_group_t;
static const lcd_map_group_t k_lcd_groups[11] = {
    { 0u, 0u, 12u },
    { 2u, 12u, 24u },
    { 10u, 36u, 17u },
    { 11u, 53u, 6u },
    { 12u, 59u, 12u },
    { 13u, 71u, 18u },
    { 14u, 89u, 12u },
    { 15u, 101u, 12u },
    { 16u, 113u, 12u },
    { 17u, 125u, 6u },
    { 18u, 131u, 12u },
};

void Send_DisplayData(void *instance, void *pipeline)
{
    if(nd_mbase_Page_ID(nd_mb_mbase(instance)) == 0xFFFF)
    {
        for( uint8_t i=0;i<MaxLcd;i++ )
        {
            Lcdcon[i] = 0xFF;
        }
    }
    for (uint8_t g = 0; g < sizeof(k_lcd_groups) / sizeof(k_lcd_groups[0]); g++) {
        const lcd_map_group_t *group = &k_lcd_groups[g];
        uint32_t word = 0;
        for (uint8_t i = 0; i < group->count; i++) {
            uint16_t entry = k_lcd_map[group->start + i];
            uint8_t src = (uint8_t)(entry & 0xFFu);
            uint8_t dst = (uint8_t)(entry >> 8);
            if (Lcdcon[src >> 3] & (1u << (src & 7u))) {
                word |= (uint32_t)1u << dst;
            }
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
	
    nd_backlight_set(stategrid_backlight_port(instance), 1);
	if((nd_mbase_lcd_poweron_all_dis_time(nd_mb_mbase(instance)) > 30) || (nd_mbase_lcd_poweron_all_dis_time(nd_mb_mbase(instance)) == 0))
		nd_mbase_AutoInv(nd_mb_mbase(instance)) = 5;
    else
        nd_mbase_AutoInv(nd_mb_mbase(instance)) = nd_mbase_lcd_poweron_all_dis_time(nd_mb_mbase(instance));
   
	nd_mbase_AutoPtr(nd_mb_mbase(instance)) = 0xFF;
	nd_mbase_Page_ID(nd_mb_mbase(instance)) = 0xFFFF;
    
    nd_mbase_KeyPtr(nd_mb_mbase(instance)) = 0;
    nd_mbase_KeyInv(nd_mb_mbase(instance)) = 0;
    nd_mbase_Key(nd_mb_mbase(instance)) = 0;
    
    Send_DisplayData(instance, pipeline);
    
}

/***********************************************************************/
/*  函数名称：Key_Display                                              */
/*  函数功能：获取按键显的显示项ID                                     */
/***********************************************************************/
void Key_Display(void *instance, void *pipeline, uint8_t ctr)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint16_t pageid=0;
    uint32_t    s_index = 0;
    
    if(ctr == MSG_PAGE_KEY_UP)    //按键
    {
        Flag.Run |= F_Disp;
        if( *display_power_state(instance) == AC_POWER_ON )
        {
            nd_mbase_BackLightTmr(nd_mb_mbase(instance)) = nd_mbase_backlight_key_time(nd_mb_mbase(instance));//按键时,背光点亮
            nd_backlight_set(stategrid_backlight_port(instance), 1);
        }
        else
        {
            if(ANA_GetStatus(ANA_STATUS_COMP1) == 0)
            {
                nd_mbase_Key(nd_mb_mbase(instance)) &= ~F_KeyAwake;
                Flag.Disp |= (F_DispPause+F_DispStop+F_DispOff);
                return;
            }
            Flag.Disp &= ~F_DispStop;
            if( ((nd_mbase_Key(nd_mb_mbase(instance)) & F_KeyAwake) == 0))// && (Flag.Disp & F_DispOff) )
            {
                Flag.Disp &= ~F_DispPause;
                nd_mbase_Key(nd_mb_mbase(instance)) |= F_KeyAwake;
                Flag.Disp &= ~F_DispOff;
                nd_mbase_AutoPtr(nd_mb_mbase(instance)) = 0xFF;
                nd_mbase_AutoInv(nd_mb_mbase(instance)) = 0;
                lcd_init(AC_POWER_ON);
                return;
            }
        }

        if( (nd_mbase_Key(nd_mb_mbase(instance)) & F_KeyDispay) == 0 )
        {
            nd_mbase_Key(nd_mb_mbase(instance)) |= F_KeyDispay;
            nd_mbase_KeyPtr(nd_mb_mbase(instance)) = 0xFF;
        }

        if(nd_mbase_lcd_keydis_list_num(nd_mb_mbase(instance)) > 0)
        {
            if( nd_mbase_KeyPtr(nd_mb_mbase(instance)) >= (nd_mbase_lcd_keydis_list_num(nd_mb_mbase(instance))-1) )
                nd_mbase_KeyPtr(nd_mb_mbase(instance)) = 0;
            else
                nd_mbase_KeyPtr(nd_mb_mbase(instance))++;
        }
        else
        {
            nd_mbase_KeyPtr(nd_mb_mbase(instance)) = 0;
        }
        
        s_index = ((RES_DEV_EEPROM << 24) + (mbase_block_parameter << 16) + KeyDisplayList + nd_mbase_KeyPtr(nd_mb_mbase(instance)));
        nd_get_index_port(port, s_index, (uint8_t*)&pageid, 2);
        if(pageid ==  0xFFFF)    pageid = 0xA001;
        nd_mbase_Page_ID(nd_mb_mbase(instance)) = pageid;
        
        if( *display_power_state(instance) == AC_POWER_ON )
        {
            if( nd_mbase_lcd_keydis_keep_sec(nd_mb_mbase(instance)) == 0 )
                nd_mbase_KeyInv(nd_mb_mbase(instance)) = 5;
            else
                nd_mbase_KeyInv(nd_mb_mbase(instance)) = nd_mbase_lcd_keydis_keep_sec(nd_mb_mbase(instance));
        }
        else
            nd_mbase_KeyInv(nd_mb_mbase(instance)) = nd_mbase_lcd_nopower_key_keep_sec(nd_mb_mbase(instance)) + 1;
    }
    
    if( (nd_mbase_Key(nd_mb_mbase(instance)) & F_KeyDispay) && (nd_mbase_KeyInv(nd_mb_mbase(instance)) == 0) )//退出键显
	{
		nd_mbase_Key(nd_mb_mbase(instance)) &= ~F_KeyDispay;
		nd_mbase_AutoPtr(nd_mb_mbase(instance)) = 0xFF;
		if( *display_power_state(instance) != AC_POWER_ON )//按键显示结束后,进入掉电暂显
		{
			Flag.Disp |= (F_DispPause+F_DispStop+F_DispOff);
            nd_mbase_Key(nd_mb_mbase(instance)) &= ~F_KeyAwake;
		}
	}
}

/***********************************************************************/
/*  函数名称：Get_DisplayPage                                          */
/*  函数功能：获取轮显的显示项ID                                       */
/***********************************************************************/
void Get_DisplayPage(void *instance, void *pipeline)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint16_t pageid;
    uint32_t s_index = 0;
      
	if( (nd_mbase_Key(nd_mb_mbase(instance)) & F_KeyDispay) == 0 )//轮显
	{
		if( nd_mbase_AutoInv(nd_mb_mbase(instance)) == 0 )
		{
            if( (*display_power_state(instance) != AC_POWER_ON) && ((nd_mbase_AutoPtr(nd_mb_mbase(instance)) == (nd_mbase_lcd_autodis_list_num(nd_mb_mbase(instance))-1))) )//自动循环显示一遍后，进入掉电暂显
			{
                memset((uint8_t *)&nd_mbase_AutoPtr(nd_mb_mbase(instance)), 0x00, 10);
                nd_mbase_Key(nd_mb_mbase(instance)) &= ~F_KeyAwake;
				Flag.Disp |= (F_DispPause+F_DispStop+F_DispOff);
				return;
			}
			//获取轮显显示时间
            nd_mbase_AutoInv(nd_mb_mbase(instance)) = nd_mbase_lcd_autodis_keep_sec(nd_mb_mbase(instance));
			if( (nd_mbase_AutoInv(nd_mb_mbase(instance)) < 0x05) || (nd_mbase_AutoInv(nd_mb_mbase(instance)) > 0x20) )
				nd_mbase_AutoInv(nd_mb_mbase(instance)) = 5;
            
			//获取轮显显示屏数
			if( nd_mbase_lcd_autodis_list_num(nd_mb_mbase(instance)) > 0 )
            {            
                if( nd_mbase_AutoPtr(nd_mb_mbase(instance)) >= (nd_mbase_lcd_autodis_list_num(nd_mb_mbase(instance))-1) )
                    nd_mbase_AutoPtr(nd_mb_mbase(instance)) = 0;
                else
                    nd_mbase_AutoPtr(nd_mb_mbase(instance))++;
            }
            else
            {
                nd_mbase_AutoPtr(nd_mb_mbase(instance)) = 0;
            }
            
            s_index = ((RES_DEV_EEPROM << 24) + (mbase_block_parameter << 16) + AutoDisplayList + nd_mbase_AutoPtr(nd_mb_mbase(instance)));
            nd_get_index_port(port, s_index, (uint8_t*)&pageid, 2);
            if(pageid ==  0xFFFF)    pageid = 0xA001;
            nd_mbase_Page_ID(nd_mb_mbase(instance)) = pageid;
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

	if( Lenth >= 5 ) return;
	while( Lenth > 0 )
	{
		Lcdcon[i] = NumSeg[*Addr & 0x0F];
		if(i>0) i--;
		Lcdcon[i] = NumSeg[((*Addr)>>4) & 0x0F];
		if(i>0) i--;
		Addr++;
		Lenth--;
	}
}

//电能小数尾数及借位处理
void display_energy_pro(void *instance, void *pipeline, uint8_t *data, uint8_t id)
{
    uint8_t EnergyDot,i,borrownum=0;
    long long energy_p=0,p_max=0;//正向，反向
    
    nd_mbase_disp_borrow(nd_mb_mbase(instance)) = 0;
    
    EnergyDot = nd_mbase_energy_point(nd_mb_mbase(instance));
    
    mem_swap_cpy((uint8_t*)&energy_p, data, 8);

    switch(EnergyDot)
    {
        case 0:
            energy_p = nd_div_s64_u32(energy_p, 10000u);
            break;
        case 1:
            energy_p = nd_div_s64_u32(energy_p, 1000u);
            break;
        case 2:
            energy_p = nd_div_s64_u32(energy_p, 100u);
            break;
        case 3:
            energy_p = nd_div_s64_u32(energy_p, 10u);
            break;
        case 4:
            break;
        default:
            energy_p = nd_div_s64_u32(energy_p, 100u);
            break;
    }
    /*
    if(nd_mbase_disp_borrow(nd_mb_mbase(instance)) != 0)
    {
        for(i=0; i<nd_mbase_disp_borrow(nd_mb_mbase(instance)); i++)
        {
            energy_p = energy_p / 10;
        }
    }*/
    
    p_max = 99999999;
    
    for(i=0; i<EnergyDot; i++)
    {
        if(energy_p >= 0)
        {
            if(energy_p > p_max)
            {
                energy_p = nd_div_s64_u32(energy_p, 10u);
                borrownum++;
            }
            else
            {
                break;
            }

        }
        else
        {
            if(energy_p < (-p_max))
            {
                energy_p = nd_div_s64_u32(energy_p, 10u);
                borrownum++;
            }
            else
            {
                break;
            }
        }
    }
    
    if(borrownum > nd_mbase_disp_borrow(nd_mb_mbase(instance)))
    {
        nd_mbase_disp_borrow(nd_mb_mbase(instance)) = borrownum;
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
	memcpy( SignBuf, SIGN_NULL, 8 );
    
    temp = DispData_BCD + 4;
    if(D2 == 0x00)    //当前
        *SignBuf = Sign_dangqian;//当前
    else
    {
        *SignBuf = D2;
        *(SignBuf+1) = Sign_shangyue;
    }
    *(SignBuf+2) = Sign_kWh;//注意：Sign_dot2一定要在Sign_kWh之后的寄存器
    *(SignBuf+3) = Sign_dot2;
    *(SignBuf+4) = Sign_dianliang;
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
    Info = temp;
	return Info;
}

/***********************************************************************/
/*  函数名称：Display_Meter                                            */
/*  函数功能：显示电表相关指示信息                                     */
/***********************************************************************/
void Display_Meter(void *instance, void *pipeline)
{

	if( nd_mbase_Page_ID(nd_mb_mbase(instance)) == 0xFFFF ) return;//当前全屏显，则返回
	
    if( nd_mbase_key_state(nd_mb_mbase(instance)) == true )   //秘钥状态，小房子显示	
        Lcdcon[18] |= DS_Chr_Lab;  
    if(( nd_mbase_mac_suspend_state(nd_mb_mbase(instance)) == true ) || (nd_mbase_password_err_cnt(nd_mb_mbase(instance)) >= 3))   //MAC锁
        Lcdcon[17] |= DS_Chr_Lock;      
	
	if( *display_power_state(instance) == AC_POWER_ON )
	{
		if( nd_mbase_infrared_auth_timeout(nd_mb_mbase(instance)) > 0 )//红外认证有效
            Lcdcon[17] |= DS_Chr_KeyProgram;
		//通讯指示
		if( nd_mbase_commdisp_ir485(nd_mb_mbase(instance)) > 0 ) 
		{
			Lcdcon[18] |= DS_Chr_Comm;
		}
		
		if( nd_mbase_commdisp_plc(nd_mb_mbase(instance)) > 0 ) 
		{
			Lcdcon[19] |= DS_Chr_CommPLC;
		}

        if( nd_mbase_power_dir(nd_mb_mbase(instance)) == true )  //电流反向
        {
            Lcdcon[18] |= DS_Chr_Reverse;
            if((nd_mbase_Page_ID(nd_mb_mbase(instance)) == 0xA006) || (nd_mbase_Page_ID(nd_mb_mbase(instance)) == 0xA00A) || (nd_mbase_Page_ID(nd_mb_mbase(instance)) == 0xA00B) 
              || (nd_mbase_Page_ID(nd_mb_mbase(instance)) == 0xA012) || (nd_mbase_Page_ID(nd_mb_mbase(instance)) == 0xA013)) 
            {
                Lcdcon[12] |= DS_Chr_Xiang;
				Lcdcon[16] |= DS_Chr_Fan;
            }
        }
        if(nd_mbase_current_n(nd_mb_mbase(instance)) < 0)
        {
            if(nd_mbase_Page_ID(nd_mb_mbase(instance)) == 0xA009)
            {
                Lcdcon[12] |= DS_Chr_Xiang;
				Lcdcon[16] |= DS_Chr_Fan;
            }
        }
                
		if(nd_mbase_RtcBat_UnderV_state(nd_mb_mbase(instance)) == true)//电池欠压指示
            Lcdcon[18] |= DS_Chr_Bat;
		//密码验证闭锁指示
		//Lcdcon[17] |= DS_Chr_Lock;
		
		if( nd_mbase_lcd_12_mean(nd_mb_mbase(instance)) == true )
		{
			//费率电价主、副表指示
			if( nd_mbase_TouPriceTable(nd_mb_mbase(instance)) == true ) 
			{
				Lcdcon[15] |= DS_Chr_TouTable1;
				Lcdcon[14] |= DS_Chr_TouTable2;
			}
			else  
              Lcdcon[15] |= DS_Chr_TouTable1;
		}
		else
		{
			//日时段主、副表指示
			//if( mbase_control_block->DayTable == 0 ) 
              Lcdcon[15] |= DS_Chr_TouTable1;
			//else 
              //Lcdcon[14] |= DS_Chr_TouTable2;
            if( nd_mbase_Disp12(nd_mb_mbase(instance)) == 1)
            {
                Lcdcon[15] |= DS_Chr_TouTable1;
                Lcdcon[14] |= DS_Chr_TouTable2;
            }
		}

		//分时费率指示
        Lcdcon[14] |= DS_Chr_T;
        if(nd_mbase_TOUNo(nd_mb_mbase(instance)) < 10)    Lcdcon[11] |= NumSeg[nd_mbase_TOUNo(nd_mb_mbase(instance))];
        else
        {
            Lcdcon[13] |= DS_Chr_L18;
            Lcdcon[11] |= NumSeg[nd_mbase_TOUNo(nd_mb_mbase(instance))-10];
        }
                    
		//闪烁
		if( (Flag.Disp & F_DispFlash) == 0 )
		{
			if( nd_mbase_sta(nd_mb_mbase(instance)) & F_RemoteAlarm )
				Lcdcon[12] |=  (DS_Chr_GouDian);
			if((nd_mbase_alarmmin(nd_mb_mbase(instance)) > 0) || (nd_mbase_imaxmin(nd_mb_mbase(instance)) > 0))//跳闸延时过程中指示(闪烁"拉闸)
				Lcdcon[13] |= DS_Chr_LaZha;
            if(nd_mbase_factor_mode(nd_mb_mbase(instance)) == true)//工厂模式
                Lcdcon[17] |= DS_Chr_KeyProgram;
            Flag.Disp |= F_DispFlash;
		}
		else
		{
			if( nd_mbase_sta(nd_mb_mbase(instance)) & F_RemoteAlarm )
				Lcdcon[12] &= ~(DS_Chr_GouDian);
			if((nd_mbase_alarmmin(nd_mb_mbase(instance)) > 0) || (nd_mbase_imaxmin(nd_mb_mbase(instance)) > 0))
				Lcdcon[13] &= ~DS_Chr_LaZha;
            if(nd_mbase_factor_mode(nd_mb_mbase(instance)) == true)
                Lcdcon[17] &= ~DS_Chr_KeyProgram;
            Flag.Disp &= ~F_DispFlash;
		}
		//继电器状态指示
//		if( (Flag.Relay & F_StateOff) && (Flag.Relay & F_RelayOff) 
//		&& (((Credit_Block.Credit.Amount+MeterPara_Block.MeterPara.OverdraftCredit) <= 0) || ( (Credit_Block.Credit.Amount <= MeterPara_Block.MeterPara.RelayOnCredit)&&(Flag.MeterState & F_RelayOffed) ) || (Flag.RemoteCmd & F_RemoteRelayOff))) 
		if(((nd_mbase_sta(nd_mb_mbase(instance)) & F_RemoteRelayOff) || (nd_mbase_sta(nd_mb_mbase(instance)) & F_RemoteGaoJing0) || (nd_mbase_sta(nd_mb_mbase(instance)) & F_RemoteGaoJing1))
           && ((nd_mbase_sta(nd_mb_mbase(instance)) & F_RemoteRelayOn) != F_RemoteRelayOn))    //拉闸
        {
            if((nd_mbase_alarmmin(nd_mb_mbase(instance)) == 0) && (nd_mbase_imaxmin(nd_mb_mbase(instance)) == 0))   Lcdcon[13] |= DS_Chr_LaZha;
        }
        else
        {
            Lcdcon[13] &= ~DS_Chr_LaZha;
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
	unsigned char Len,i;
	unsigned long long Tmp=0;  long long sign_Tmp64=0; int32_t tmp32 = 0;
	unsigned char Sign = 0;
	Len = (unsigned char)(Info & DispDataLen);
//	MemType = (unsigned char)((Info>>6) & MEMVALUE);
	
	switch(id)
    {
        case 0xA001://日期
            for(i=0;i<3;i++)    Buffer[i] = BYTE_BCD(*(data+i));
            break;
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
                Lcdcon[19] |= DS_Chr_Fu;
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
				Lcdcon[19] |= DS_Chr_Fu;
			}	     		
		}*/
	}
 	DispNum( Buffer, Len );
	if( 0x5A == Sign )
	{
		for(Sign=0;Sign<5;Sign++)
		{
			if(Lcdcon[Sign] != NumSeg[0])
				break;
		}
		if(Sign == 0)
			Lcdcon[19] |= DS_Chr_Fu;
		else
			Lcdcon[Sign-1] = DS_Chr__;
	}
}

/***********************************************************************/
/*  函数名称：ZeroDark                                                 */
/*  函数功能：高位0不显示                                              */
/*  输入参数：i：最多不显示的个数                                      */
/***********************************************************************/
void ZeroDark( unsigned char i )
{
	unsigned char j;

	for( j=0;j<i;j++)
	{
		if( (Lcdcon[j] == NumSeg[0]) || (Lcdcon[j] == 0) )
			Lcdcon[j] = 0;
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
	unsigned char j,EnergyDot = 2, PowerDot = 4,i=0;
	unsigned char ID1L;
    
    EnergyDot = nd_mbase_energy_point(nd_mb_mbase(instance));
    PowerDot = nd_mbase_power_point(nd_mb_mbase(instance));
    
    if(nd_mbase_disp_borrow(nd_mb_mbase(instance)) != 0)   //借位
    {
        if(EnergyDot >= nd_mbase_disp_borrow(nd_mb_mbase(instance)))
            EnergyDot = EnergyDot - nd_mbase_disp_borrow(nd_mb_mbase(instance));
    }
    
	ID1L = (unsigned char)(nd_mbase_Page_ID(nd_mb_mbase(instance)) & 0x000F);
    if(ID1L >= 1)    ID1L = ID1L - 1;
    
    for( j=0;j<9;j++ )
    {
        unsigned char sign = *SignBuf;
        switch( sign )
        {
        case Sign_kWh:
            Lcdcon[14] |= DS_Chr_kW;
            Lcdcon[13] |= DS_Chr_h;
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
            Lcdcon[14] |= DS_Chr_kW;
            if( PowerDot <= 3 )
            {
                memset( Buffer, NumSeg[0], 8 );
                memcpy( (unsigned char*)&Buffer[6-PowerDot], (unsigned char*)&Lcdcon[2], 2+PowerDot );
                memcpy( Lcdcon, Buffer, 8 );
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
            Lcdcon[16] |= DS_Chr_Dot22;
            Lcdcon[12] |= DS_Chr_Dot42;
            /* fall through */
        case Sign_date:
            Lcdcon[15] |= DS_Chr_Dot2;
            Lcdcon[12] |= DS_Chr_Dot4;
            break;
        case Sign_FeiLvNum:
            if(ID1L >= 10)
            {
                ID1L = ID1L - 10;
                Lcdcon[13] |= DS_Chr_P2;
                Lcdcon[9] |= NumSeg[ID1L&0x0F];
                Lcdcon[13] |= DS_Chr_FeiLv;
            }
            else if(ID1L == 0)
                Lcdcon[12] |= DS_Chr_Zong;
            else
            {
                Lcdcon[9] |= NumSeg[ID1L];
                Lcdcon[13] |= DS_Chr_FeiLv;
            }
            break;
        case Sign_10: case Sign_11: case Sign_12: case Sign_13:
        case Sign_14: case Sign_15: case Sign_16: case Sign_17:
        case Sign_18:
            Lcdcon[18] |= DS_Chr_P0;
            sign -= 10;
            *SignBuf = sign;
            /* fall through */
        case Sign_1: case Sign_2: case Sign_3: case Sign_4:
        case Sign_5: case Sign_6: case Sign_7: case Sign_8:
        case Sign_9:
            Lcdcon[8] |= NumSeg[sign];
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
            if(sign == Sign_dot1) ZeroDark(6);
            else if(sign == Sign_dot2) ZeroDark(5);
            else if(sign == Sign_dot3) ZeroDark(4);
            else if(sign == Sign_dot4) ZeroDark(3);
            else if(sign == Sign_changshu) ZeroDark(4);
            for (unsigned char k = 0; k < sizeof(k_simple)/sizeof(k_simple[0]); k++)
            {
                if (k_simple[k].sign != sign) continue;
                Lcdcon[k_simple[k].i1] |= k_simple[k].m1;
                if (k_simple[k].i2 != 0)
                    Lcdcon[k_simple[k].i2] |= k_simple[k].m2;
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
	unsigned long Info=0,Info1;
	unsigned char SignBuf[9]={0,};
    signed long value=0;
    uint16_t year;
    struct idmatch
    {
        unsigned short id;
        unsigned char* addr;
    };
    struct idmatch idbuf[] = 
    {
        0xA001, (unsigned char*)display_time(instance)->tm_mday, //日期
        0xA002, (unsigned char*)display_time(instance)->tm_sec,  //时间
        0xA003, (unsigned char*)&nd_mbase_voltage_ac(nd_mb_mbase(instance)), //电压
        0xA006, (unsigned char*)&nd_mbase_current_l(nd_mb_mbase(instance)), //火线电流
        0xA009, (unsigned char*)&nd_mbase_current_n(nd_mb_mbase(instance)), //零线电流
        0xA00A, (unsigned char*)&nd_mbase_active_power(nd_mb_mbase(instance)), //A相功率
        0xA00B, (unsigned char*)&nd_mbase_active_power(nd_mb_mbase(instance)), //A相功率
        0xA012, (unsigned char*)&nd_mbase_power_factor(nd_mb_mbase(instance)), //A相功率因数
        0xA013, (unsigned char*)&nd_mbase_power_factor(nd_mb_mbase(instance)), //A相功率因数
    };
    
    //nd_mbase_Page_ID(nd_mb_mbase(instance)) = 0xA002;
    
	if( nd_mbase_Page_ID(nd_mb_mbase(instance)) == 0xFFFF ) return;//当前全屏显,则返回
    Info1 = GetDispAddrInfo( instance, pipeline, nd_mbase_Page_ID(nd_mb_mbase(instance)), buf, Info, SignBuf);
    if(Info1 == 1)
    {
        for( i=0;i<DisplayTabNum;i++ )
        {
            if(nd_mbase_Page_ID(nd_mb_mbase(instance)) == DisplayTab[i].Id) 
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
                    memcpy((uint8_t*)&year, (uint8_t*)&temp[5],2);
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
                if((Info1 & DispData_Sign) == DispData_Sign)
                {
                    memcpy((unsigned char*)&value, (unsigned char*)idbuf[i].addr, 4);
                    if(value<0)
                    {
                        value = ~value + 1;
                    }
                    memcpy(buf, (unsigned char*)&value, Len);
                }
                else
                    memcpy(buf, (unsigned char*)idbuf[i].addr, Len);
            }
        }
        memcpy( SignBuf, (unsigned char*)DisplayTab[i].Sign, 9 );
    }
	//清屏
	ClearLCD();
	//显示数据
	Disp_Value( nd_mbase_Page_ID(nd_mb_mbase(instance)), buf, Info1 );
	//显示字符和单位
	Disp_Char( instance, pipeline, SignBuf );
}

/***********************************************************************/
/*  函数名称：Display                                                  */
/*  函数功能：液晶显示                                                 */
/***********************************************************************/
void Display(void *instance, void *pipeline)
{
    
    if(*display_power_state(instance) != AC_POWER_ON)
    {
        if(ANA_GetStatus(ANA_STATUS_COMP1)==0)
        {
            memset((uint8_t *)&nd_mbase_AutoPtr(nd_mb_mbase(instance)), 0x00, 10);
            nd_mbase_Key(nd_mb_mbase(instance)) &= ~F_KeyAwake;
            Flag.Disp |= (F_DispPause+F_DispStop+F_DispOff);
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



