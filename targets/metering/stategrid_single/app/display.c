#include "target.h"
#ifdef TEST_HIL
#include "test_hil_snapshot.h"
#endif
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
    unsigned short id;
    unsigned char info;
    unsigned char flags;
    unsigned char oad[4];
} DISPLAYPAGE;

static const uint16_t k_page_info[7] = {
    DispData_RAM + 3,
    DispData_RAM + DispData_HEX + 2,
    DispData_RAM + DispData_Sign + DispData_HEX + 3,
    DispData_RAM + DispData_Sign + DispData_HEX + 2,
    DispData_E2PROM + DispData_BCD + 2,
    DispData_E2PROM + DispData_BCD + 4,
    DispData_E2PROM + DispData_HEX + 4,
};

static const DISPLAYPAGE DisplayPages[] =
{
    { 0xA001, 0, 0x18, { 0x40, 0x00, 0x02, 0x00 } },
    { 0xA002, 0, 0x29, { 0x40, 0x00, 0x02, 0x00 } },
    { 0xA003, 0x01, 0x01, { 0x20, 0x00, 0x02, 0x01 } },
    { 0xA006, 0x22, 0x02, { 0x20, 0x01, 0x02, 0x01 } },
    { 0xA009, 0xA2, 0x03, { 0x20, 0x01, 0x04, 0x00 } },
    { 0xA00A, 0x42, 0x04, { 0x20, 0x04, 0x02, 0x01 } },
    { 0xA00B, 0x42, 0x04, { 0x20, 0x04, 0x02, 0x02 } },
    { 0xA012, 0xE3, 0x05, { 0x20, 0x0A, 0x02, 0x01 } },
    { 0xA013, 0xE3, 0x05, { 0x20, 0x0A, 0x02, 0x02 } },
    { 0xB001, 4, 0x10, { 0x40, 0x01, 0x02, 0x00 } },
    { 0xB002, 5, 0x20, { 0x40, 0x01, 0x02, 0x00 } },
    { 0xB003, 4, 0x16, { 0x40, 0x02, 0x02, 0x00 } },
    { 0xB004, 5, 0x26, { 0x40, 0x02, 0x02, 0x00 } },
    { 0xB005, 4, 0x17, { 0x40, 0x03, 0x02, 0x00 } },
    { 0xB006, 5, 0x27, { 0x40, 0x03, 0x02, 0x00 } },
    { 0xB007, 6, 0x0A, { 0x41, 0x09, 0x02, 0x00 } },};

#define DisplayTabNum (sizeof(DisplayPages) / sizeof(DisplayPages[0]))
#define displaytablenum DisplayTabNum

typedef struct
{
    unsigned char Alarm;
    unsigned char Disp;
    unsigned char Key;
    unsigned char Run;
} FLAG;

#define Flag (stategrid_board_root()->display.flag)
#define Lcdcon (stategrid_board_root()->display.lcdcon)
#define Buffer (stategrid_board_root()->display.buffer)

static const unsigned char k_signs[11][4] = {
    { 0, 0, 0, 0 },
    { Sign_dot1, Sign_Dianya, 0, 0 },
    { Sign_dot3, Sign_Dianliu, 0, 0 },
    { Sign_dot3, Sign_Linxiandianliu, 0, 0 },
    { Sign_kW, Sign_dot4, Sign_Gonglv, 0 },
    { Sign_dot3, Sign_Gonglvyinsu, 0, 0 },
    { Sign_biaohao, 0, 0, 0 },
    { Sign_huhao, 0, 0, 0 },
    { Sign_shi, Sign_jian2, Sign_date, Sign_dangqian },
    { Sign_shi, Sign_jian2, Sign_time, Sign_dangqian },
    { Sign_changshu, 0, 0, 0 },
};

static void HEX64_BCD( unsigned char* BCD, uint32_t v )
{
    if (v > 99999999u) {
        v %= 100000000u;
    }
    HEX_BCD(BCD, v);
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

static uint32_t display_rd32(const unsigned char *p)
{
    return buf_to_uint32_lsb((unsigned char *)p);
}

static void display_wr32(unsigned char *p, uint32_t v)
{
    (void)uint32_to_buf_lsb(v, (uint8_t *)p);
}

static unsigned char display_energy_id_from_oad(uint32_t oad,
                                                unsigned short *id,
                                                unsigned char need_dot)
{
    int base = display_energy_base_index(oad);
    if (base < 0) return 0;
    unsigned char idl = (unsigned char)(oad & 0xFFul);
    if (need_dot && (idl == 0 || idl > (ND_TARIFF_MAX_FEES + 1))) {
        return 0;
    }
    if (idl > 0x0D) return 0;
    *id |= (unsigned short)((0xC000u + (unsigned short)(base << 11)) | idl);
    return 1;
}

unsigned char display_id_to_oad(unsigned short id, unsigned char *oad)
{
    unsigned char len = 0;
    for(unsigned short idh = 0; idh < displaytablenum; idh++)
    {
        const DISPLAYPAGE *pg = &DisplayPages[idh];
        if(id == pg->id)
        {
            oad[0] = pg->oad[3];
            oad[1] = pg->oad[2];
            oad[2] = pg->oad[1];
            oad[3] = pg->oad[0];
            oad[4] = (unsigned char)(pg->flags >> 4);
            return 5;
        }
    }
    unsigned char idmid = (unsigned char)((id & 0x07F0) >> 4);
    unsigned char idl = (unsigned char)(id & 0x000F);
    if(idl > 0x0D)  return 1;
    if(idmid > 0x18)    return 1;
    int base = display_energy_id_index((unsigned short)(id & 0xF800));
    if (base < 0) return 1;
    uint32_t oad2 = k_display_energy_bases[base] + idl;
    if(idmid == 0)
    {
        display_wr32(oad, oad2);
        oad[4] = 0;
        len = 5;
    }
    else
    {
        display_wr32(oad, 0x50050200u + idmid);
        display_wr32(oad+4, oad2);
        oad[8] = 0;
        len = 9;
    }
    return len;
}

unsigned short display_oad_to_id(unsigned char *oad, unsigned char *oad_son,
                                 unsigned char Sequ, unsigned char len)
{
    unsigned short id = 0;
    uint32_t oad1, oad2;
    unsigned char need_dot;

    if(len == 4)
    {
        oad1 = display_rd32(oad);
        for(unsigned char i=0; i<displaytablenum; i++)
        {
            const DISPLAYPAGE *pg = &DisplayPages[i];
            if((oad1 == buf_to_uint32_msb((uint8_t *)pg->oad))
               && (Sequ == (unsigned char)(pg->flags >> 4)))
            {
                return pg->id;
            }
        }
        if(Sequ > 0) return 0;
        oad2 = oad1;
        need_dot = 1;
    }
    else if(len == 8)
    {
        if(Sequ > 0) return 0;
        oad1 = display_rd32(oad);
        if((oad1 & 0xFFFFFF00ul) != 0x50050200ul) return 0;
        unsigned char idmid = (unsigned char)(oad1 & 0xFFul);
        if((idmid > 0x18) || (idmid == 0)) return 0;
        id = (unsigned short)((unsigned short)idmid << 4);
        oad2 = display_rd32(oad_son);
        need_dot = 0;
    }
    else
    {
        return 0;
    }
    if(!display_energy_id_from_oad(oad2, &id, need_dot)) return 0;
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

static void ClearLCD(void)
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

static void Send_DisplayData(void *instance, void *pipeline, uint8_t *lcd,
                             uint16_t pageid)
{
    (void)instance; (void)pipeline;
    if(pageid == 0xFFFF)
    {
        memset(lcd, 0xFF, MaxLcd);
    }
    const lcd_map_group_t *group = k_lcd_groups;
    for (uint8_t g = 0; g < 11u; g++, group++) {
        uint32_t word = 0;
        const uint8_t *src = k_lcd_src + group->start;
        uint8_t dst = group->dst;
        uint8_t count = group->count;
        while (count--) {
            uint8_t bit = *src++;
            word |= (uint32_t)(((lcd[bit >> 3] >> (bit & 7u)) & 1u)) << dst;
            dst += ((dst & 7u) == 5u) ? 3u : 1u;
        }
        LCD->FB[group->word] = word;
    }
#ifdef TEST_HIL
    (void)nd_test_hil_lcd_crc32(&LCD->FB[0], ND_TEST_HIL_LCD_WORDS);
#endif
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
    
    Send_DisplayData(instance, pipeline, display_lcd(), nd_mbase_Page_ID(m));
}

static uint8_t display_list_step(uint8_t ptr, uint8_t num)
{
    if (num == 0 || ptr >= (uint8_t)(num - 1))
        return 0;
    return (uint8_t)(ptr + 1);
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
    int power_on = (*display_power_state(instance) == AC_POWER_ON);
    
    if(ctr == MSG_PAGE_KEY_UP)    //按键
    {
        dispflag[2] |= F_Disp;
        if( power_on )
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

        nd_mbase_KeyPtr(m) = display_list_step(nd_mbase_KeyPtr(m),
            nd_mbase_lcd_keydis_list_num(m));
        
        nd_mbase_Page_ID(m) = display_page_read(port,
            KeyDisplayList + nd_mbase_KeyPtr(m));
        
        if( power_on )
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
		if( !power_on )//按键显示结束后,进入掉电暂显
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
static void Get_DisplayPage(void *instance, void *pipeline,
                            struct mbase_control_block_t *m, uint8_t *dispflag)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    (void)pipeline;
	if( (nd_mbase_Key(m) & F_KeyDispay) == 0 )
	{
		if( nd_mbase_AutoInv(m) == 0 )
		{
            uint8_t num = nd_mbase_lcd_autodis_list_num(m);
            if( (*display_power_state(instance) != AC_POWER_ON) && ((nd_mbase_AutoPtr(m) == (num-1))) )
			{
                memset((uint8_t *)&nd_mbase_AutoPtr(m), 0x00, 10);
                nd_mbase_Key(m) &= ~F_KeyAwake;
				(*dispflag) |= (F_DispPause+F_DispStop+F_DispOff);
				return;
			}
            uint16_t keep = nd_mbase_lcd_autodis_keep_sec(m);
			if( (keep < 0x05) || (keep > 0x20) )
				keep = 5;
            nd_mbase_AutoInv(m) = keep;
            uint8_t ptr = display_list_step(nd_mbase_AutoPtr(m), num);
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
static void DispNum( unsigned char* Addr, unsigned char Lenth )
{
    uint8_t *lcd = display_lcd();
    uint8_t i = 7;

    if( Lenth >= 5 ) return;
    while( Lenth-- )
    {
        lcd[i] = NumSeg[*Addr & 0x0F];
        lcd[i - 1] = NumSeg[((*Addr)>>4) & 0x0F];
        i -= 2;
        Addr++;
    }
}

//电能小数尾数及借位处理
static void display_energy_pro(void *instance, void *pipeline, uint8_t *data, uint8_t id)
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
static unsigned long GetDispAddrInfo( void *instance, void *pipeline, unsigned short ID, unsigned char* data, unsigned long Info, unsigned char* SignBuf )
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
        SignBuf[0] = Sign_dangqian;//当前
        SignBuf[1] = Sign_Null;
    }
    else
    {
        SignBuf[0] = D2;
        SignBuf[1] = Sign_shangyue;
    }
    SignBuf[2] = Sign_kWh;//注意：Sign_dot2一定要在Sign_kWh之后的寄存器
    SignBuf[3] = Sign_dot2;
    SignBuf[4] = Sign_dianliang;
    SignBuf[7] = Sign_Null;
    switch( D1 )
    {
        case 0xC0://正向
            temp |= DispData_HEX;
            SignBuf[5] = Sign_Zhengxiang;//正向
            direction = ND_DISPLAY_ENERGY_FORWARD;
            break;
        case 0xD0://反向
            temp |= DispData_HEX;
            SignBuf[5] = Sign_Fanxiang;//反向
            direction = ND_DISPLAY_ENERGY_REVERSE;
            break;
        case 0xE0://组合
            temp |= DispData_Sign+DispData_HEX;//组合有功电量最高位是符号位
            SignBuf[5] = Sign_Zuhe;//组合
            direction = ND_DISPLAY_ENERGY_COMBINED;
            break;
        default:
            return 1;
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
static void Display_Meter(void *instance, struct mbase_control_block_t *m,
                          uint8_t *lcd, uint8_t *dispflag, uint16_t pageid)
{
    uint8_t v18 = lcd[18];
	if( pageid == 0xFFFF ) return;
    if( nd_mbase_key_state(m) == true )
        v18 |= DS_Chr_Lab;  
    if(( nd_mbase_mac_suspend_state(m) == true ) || (nd_mbase_password_err_cnt(m) >= 3))
        lcd[17] |= DS_Chr_Lock;      
	if( *display_power_state(instance) == AC_POWER_ON )
	{
		if( nd_mbase_infrared_auth_timeout(m) > 0 )
            lcd[17] |= DS_Chr_KeyProgram;
		if( nd_mbase_commdisp_ir485(m) > 0 )
			v18 |= DS_Chr_Comm;
		if( nd_mbase_commdisp_plc(m) > 0 )
			lcd[19] |= DS_Chr_CommPLC;
        int phase_fan = 0;
        if( nd_mbase_power_dir(m) == true )
        {
            v18 |= DS_Chr_Reverse;
            phase_fan = ((pageid & 0xFFE0u) == 0xA000u) &&
                        ((0x000C0C40u >> (pageid & 0x1Fu)) & 1u);
        }
        if((nd_mbase_current_n(m) < 0) && (pageid == 0xA009))
            phase_fan = 1;
        if(phase_fan)
        {
            lcd[12] |= DS_Chr_Xiang;
            lcd[16] |= DS_Chr_Fan;
        }
		if(nd_mbase_RtcBat_UnderV_state(m) == true)
            v18 |= DS_Chr_Bat;
        int secondary = (nd_mbase_lcd_12_mean(m) == true)
                            ? (nd_mbase_TouPriceTable(m) == true)
                            : (nd_mbase_Disp12(m) == 1);
        lcd[15] |= DS_Chr_TouTable1;
        uint8_t l14 = (uint8_t)(lcd[14] | DS_Chr_T);
        if (secondary) l14 |= DS_Chr_TouTable2;
        lcd[14] = l14;
        uint8_t tou = nd_mbase_TOUNo(m);
        if(tou >= 10)
        {
            lcd[13] |= DS_Chr_L18;
            tou -= 10;
        }
        lcd[11] |= NumSeg[tou];
        uint8_t sta = nd_mbase_sta(m);
        int alarm = (nd_mbase_alarmmin(m) > 0) || (nd_mbase_imaxmin(m) > 0);
        int on = ((*dispflag) & F_DispFlash) == 0;
        if (sta & F_RemoteAlarm)
            display_bit(&lcd[12], DS_Chr_GouDian, on);
        if (nd_mbase_factor_mode(m) == true)
            display_bit(&lcd[17], DS_Chr_KeyProgram, on);
        (*dispflag) ^= F_DispFlash;
		if(((sta & REMOTE_CMD_REALAY_OFF_STA)
            && ((sta & F_RemoteRelayOn) != F_RemoteRelayOn)) && !alarm)
            lcd[13] |= DS_Chr_LaZha;
        else
            lcd[13] &= ~DS_Chr_LaZha;
	}
    lcd[18] = v18;
}
/***********************************************************************/
/*  函数名称：Disp_Value                                               */
/*  函数功能：显示数值                                                 */
/*  输入参数：Addr：数据地址                                           */
/*            Info：数据信息                                           */
/***********************************************************************/
static __attribute__((noinline)) void Disp_Value( unsigned short id, unsigned char *data, unsigned int Info, uint8_t *lcd )
{
	unsigned char Len,i;
	uint32_t Tmp=0;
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
                HEX_BCD_Signed((int32_t)buf_to_uint32_msb(data), Buffer, 4);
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
}

/***********************************************************************/
/*  函数名称：ZeroDark                                                 */
/*  函数功能：高位0不显示                                              */
/*  输入参数：i：最多不显示的个数                                      */
/***********************************************************************/
static void ZeroDark( unsigned char i )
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
static const uint8_t k_sign_actions[94] = {
    0xAFu, 0x00u, 0x0Fu, 0x00u, 0x90u, 0x00u, 0x6Cu, 0x00u, 0xF0u, 0x4Cu, 0x0Fu, 0x6Cu,
    0x52u, 0x00u, 0x31u, 0x00u, 0xB2u, 0x31u, 0xCDu, 0x2Eu, 0x00u, 0x00u, 0x00u, 0x00u,
    0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x0Eu, 0x00u, 0x51u, 0x00u,
    0x00u, 0x00u, 0xF1u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x8Du, 0x00u,
    0x70u, 0x00u, 0xD0u, 0x00u, 0x00u, 0x00u, 0xCFu, 0x2Eu, 0x00u, 0x00u, 0x00u, 0x00u,
    0x00u, 0x00u, 0x8Eu, 0x00u, 0xD3u, 0x6Eu, 0x00u, 0x00u, 0x4Eu, 0x00u, 0x12u, 0x6Eu,
    0x00u, 0x00u, 0xECu, 0xD1u, 0xECu, 0x10u, 0x00u, 0x00u, 0xF0u, 0x4Cu, 0x00u, 0x00u,
    0x0Fu, 0x00u, 0x30u, 0xCCu, 0x52u, 0x31u, 0x12u, 0x00u, 0xD3u, 0x00u,
};

/***********************************************************************/
/*  函数名称：Disp_Char                                                */
/*  函数功能：显示字符和单位                                           */
/*  输入参数：i：显示项在显示表格里对应的位置                          */
/***********************************************************************/
static void display_dot(unsigned char *sb, unsigned char dot, unsigned char limit)
{
    if (dot > limit) return;
    if (dot == 0)
    {
        sb[1] = 0;
        ZeroDark(7);
    }
    else
        sb[1] = (unsigned char)(Sign_dot1 + (dot - 1));
}

static void Disp_Char( void *instance, void *pipeline, unsigned char* SignBuf,
                       struct mbase_control_block_t *m, uint8_t *lcd,
                       uint16_t pageid )
{
	unsigned char EnergyDot = 2, PowerDot = 4;
    (void)pipeline;
    EnergyDot = nd_mbase_energy_point(m);
    PowerDot = nd_mbase_power_point(m);
    uint8_t borrow = nd_mbase_disp_borrow(m);
    if(borrow != 0 && EnergyDot >= borrow)
        EnergyDot = EnergyDot - borrow;
    for( unsigned char j=0;j<8;j++ )
    {
        unsigned char sign = *SignBuf;
        if ((sign >= Sign_1) && (sign <= Sign_18))
        {
            if (sign >= Sign_10)
            {
                lcd[18] |= DS_Chr_P0;
                sign -= 10;
            }
            lcd[8] |= NumSeg[sign];
            SignBuf++;
            continue;
        }
        switch( sign )
        {
        case Sign_kWh:
            lcd[14] |= DS_Chr_kW;
            lcd[13] |= DS_Chr_h;
            display_dot(SignBuf, EnergyDot, 4);
            break;
        case Sign_kW:
            lcd[14] |= DS_Chr_kW;
            if( PowerDot <= 3 )
            {
                for (int8_t k = 7; k >= 0; k--)
                    lcd[k] = (k < (int8_t)(6u - PowerDot))
                                 ? NumSeg[0] : lcd[(uint8_t)k - 4u + PowerDot];
                display_dot(SignBuf, PowerDot, 3);
            }
            break;
        case Sign_FeiLvNum: {
            unsigned char ID1L = (unsigned char)(pageid & 0x000F);
            if(ID1L >= 1)    ID1L = ID1L - 1;
            if(ID1L == 0)
            {
                lcd[12] |= DS_Chr_Zong;
                break;
            }
            if(ID1L >= 10)
            {
                ID1L = ID1L - 10;
                lcd[13] |= DS_Chr_P2;
            }
            lcd[9] |= NumSeg[ID1L];
            lcd[13] |= DS_Chr_FeiLv;
            break;
        }
        default: {
            if(sign >= Sign_dot1 && sign <= Sign_dot4)
                ZeroDark((unsigned char)(Sign_dot4 - sign + 3));
            else if(sign == Sign_changshu) ZeroDark(4);
            unsigned char off = (unsigned char)(sign - Sign_dot1);
            if (off < 47u)
            {
                for (uint8_t k = 0; k < 2u; k++)
                {
                    uint8_t a = k_sign_actions[off * 2u + k];
                    if (a != 0u)
                        lcd[a & 0x1Fu] |= (uint8_t)(1u << (a >> 5));
                }
            }
            break;
        }
        }
        SignBuf++;
    }
}
/***********************************************************************/
static void Display_Page(void *instance, void *pipeline,
                         struct mbase_control_block_t *m, uint8_t *lcd,
                         uint16_t pageid)
{
    unsigned char i,buf[40]={0},Len=0,temp[7];
	unsigned char source;
	unsigned long Info1;
	unsigned char SignBuf[9];
    signed long value=0;
    SignBuf[8] = Sign_Null;
	if( pageid == 0xFFFF ) return;
    Info1 = GetDispAddrInfo( instance, pipeline, pageid, buf, 0, SignBuf);
    if(Info1 == 1)
    {
        for( i=0;i<DisplayTabNum;i++ )
        {
            if(pageid == DisplayPages[i].id) 
                break;
        }
        if( i >= DisplayTabNum )
            i = 0;
        const DISPLAYPAGE *pg = &DisplayPages[i];
        source = ((pg->id & 0xF000u) == 0xB000u)
                     ? (unsigned char)(((pg->id - 0xB001u) >> 1) + 1u) : 0;
        unsigned char ip = pg->info;
        Info1 = k_page_info[ip & 7u];
        Len = (unsigned char)(Info1 & DispDataLen);
        if((Info1 & DispData_E2PROM) == DispData_E2PROM)
        {
            display_data(instance)->identity(instance,
                                             (nd_display_identity_t)source,
                                             buf);
        }   
        else if((Info1 & DispData_RAM) == DispData_RAM)
        {
            if((pg->id == 0xA001) || (pg->id == 0xA002))
            {
                rtc_get_from_tm(instance, temp);
                if(pg->id == 0xA001)
                {
                    uint16_t year = (uint16_t)(temp[5] | ((uint16_t)temp[6] << 8));
                    buf[0] = temp[3];
                    buf[1] = temp[4];
                    buf[2] = (unsigned char)(year - 2000u);
                }
                else
                {
                    buf[0] = temp[0];
                    buf[1] = temp[1];
                    buf[2] = temp[2];
                }
            }
            else
            {
                const uint32_t *words = &nd_mbase_voltage_ac(m);
                value = (signed long)words[ip >> 5];
                if(((Info1 & DispData_Sign) == DispData_Sign) && (value < 0))
                    value = ~value + 1;
                memcpy(buf, (unsigned char*)&value, Len);
            }
        }
        const unsigned char *sp = k_signs[pg->flags & 0x0F];
        SignBuf[0] = sp[0];
        SignBuf[1] = sp[1];
        SignBuf[2] = sp[2];
        SignBuf[3] = sp[3];
        SignBuf[4] = Sign_Null;
        SignBuf[5] = Sign_Null;
        SignBuf[6] = Sign_Null;
        SignBuf[7] = Sign_Null;
        SignBuf[8] = Sign_Null;
    }
	memset(lcd, 0x00, MaxLcd);
	Disp_Value( pageid, buf, Info1, lcd );
	Disp_Char( instance, pipeline, SignBuf, m, lcd, pageid );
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
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t *lcd = display_lcd();
    Get_DisplayPage(instance, pipeline, m, dispflag);
    uint16_t pageid = nd_mbase_Page_ID(m);
	Display_Page( instance, pipeline, m, lcd, pageid );
	Display_Meter( instance, m, lcd, dispflag, pageid );
	Send_DisplayData( instance, pipeline, lcd, pageid );
#ifdef ND_FIRMWARE_SIM
	nd_sim_lcd_snapshot();
#endif
}
