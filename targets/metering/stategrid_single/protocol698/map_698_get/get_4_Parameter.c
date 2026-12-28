#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "domains/power_control/tariff/tariff.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_object_port.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/protocol/dl698/fr_698_esam.h"
#include "components/profiles/stategrid_single/include/tariff_applications.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/core/utils/utils.h"

const uint8_t messagebuf1[8] = {0xff,0xff,0xff,0xff,0xfc, 0x00, 0x00, 0x00};
const uint8_t messagebuf2[16] = {0xff,0xfe,0xc4,0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
typedef struct 
{
    uint16_t    s_index;    //地址
    uint16_t    oad;    
    uint8_t     atr;        //属性
    uint8_t     tag;        //
    uint8_t     len;        //长度
}general_get4;

const general_get4  get4300_table[] = 
{
     //Device_descriptor,   0x0200,   0x02,     TYPE_visible_string,   33,//设备描述符
    
     Factory_No,          0x0301,   0x03,   TYPE_visible_string,    4, //厂家代码
     Version_SoftWare,    0x0302,   0x03,   TYPE_visible_string,    4, //软件版本
     Date_SoftWare,       0x0303,   0x03,   TYPE_visible_string,    6, //软件版本日期
     Version_HardWare,    0x0304,   0x03,   TYPE_visible_string,    4, //硬件版本
     Date_HardWare,       0x0305,   0x03,   TYPE_visible_string,    6, //硬件版本日期
     Extend_Info,         0x0306,   0x03,   TYPE_visible_string,    8, //扩展信息
    
     Produced_Date,       0x0400,   0x04,   TYPE_date_time_s,       7, //生产日期
//   Subset_List,         0x0500,   0x05,    2, //子设备列表(num+2*oi)
//   Protocol_List,       0x0600,   TYPE_visible_string,    20, //协议列表
//   Protocol_List,       0x0601,   TYPE_array,             20, //协议列表
     FollowReport_en,     0x0700,   0x07,   TYPE_bool,              1, //允许跟随上报
     ActiveReport_en,     0x0800,   0x08,   TYPE_bool,              1, //允许主动上报
     Comm_Master_en,      0x0900,   0x09,   TYPE_bool,              1, //允许与主站通讯
};


const general_get4  general_get4_talble[] =
{
     //Comm_Number,               0x4001,     TYPE_octet_string,      6,//表地址
     User_Number,               0x4003,     0x02,   TYPE_octet_string,      6,//客户编号
     SeasonTable_Changetime,    0x4008,     0x02,   TYPE_date_time_s,       7,//两套时区切换时间
     DayTable_Changetime,       0x4009,     0x02,   TYPE_date_time_s,       7,//两套时段切换时间
     //SecretKey_Num,             0x400F,     0x02,   TYPE_unsigned,          1,//秘钥总条数
     Meter_Num,                 0x4010,     0x02,   TYPE_unsigned,          1,//计量元件个数
     Weekend,                   0x4012,     0x02,   TYPE_bit_string,        1,//周休日特征字
     WeekendFee,                0x4013,     0x02,   TYPE_unsigned,          1,//周休日采用费率号
     Meter_CT,                  0x401C,     0x02,   TYPE_double_long_unsigned,   4,//CT
     Meter_PT,                  0x401D,     0x02,   TYPE_double_long_unsigned,   4,//PT
     Pulse_Width,               0x4102,     0x02,   TYPE_unsigned,          1,//脉冲宽度
     ASCII_AssetsMan,           0x4103,     0x02,   TYPE_visible_string,    32,//资产管理编码
     ASCII_Un,                  0x4104,     0x02,   TYPE_visible_string,    6,//额定电压
     ASCII_Ib,                  0x4105,     0x02,   TYPE_visible_string,    6,//额定电流
     ASCII_Imax,                0x4106,     0x02,   TYPE_visible_string,    6,//最大电流
     ASCII_Imin,                0x4106,     0x03,   TYPE_visible_string,    6,//最小电流
     ASCII_Itr,                 0x4106,     0x04,   TYPE_visible_string,    6,//转折电流
     ASCII_AccuracyClass1,      0x4107,     0x02,   TYPE_visible_string,    4,//有功准确度等级
     Meter_Const1,              0x4109,     0x02,   TYPE_double_long_unsigned,   4,//有功脉冲常数
     ASCII_MeterType,           0x410B,     0x02,   TYPE_visible_string,    32,//电能表型号
//     MeterRunWord,              0x4110,     TYPE_bit_string,        1,//电能表运行特征字
     SoftWareNo,                0x4111,     0x02,   TYPE_visible_string,    16,//软件备案号
//     Measure_Mode,              0x4112,     0x02,   TYPE_bit_string,        1,//有功组合特征字
     Meter_Password,            0x4401,     0x02,   TYPE_visible_string,    8,//应用连接密码
};
#define		get4num			sizeof(general_get4_talble)/sizeof(general_get4)

int get_support_protocol_list(void *instance, uint32_t id, uint8_t* buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t* p = buf;
    uint32_t addr = 0;
    uint8_t index = 0;
    uint8_t tempbuf[200] = {0};
    uint8_t *tmp1 = tempbuf,  *tmp1_cache = tempbuf;
    uint8_t *tmp2 = tempbuf + 100;
    uint8_t  i, count, len, maxlen;

    index = (uint8_t)(id & 0x000000FF);

    //tmp1 = res->tmp_buf;
    //tmp2 = tmp1 + 100;

    addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Protocol_List);
    if (nd_get_index_port(port, addr, tmp2, 76) <= 0) return -DAR_OTHERS_ERROR;
    maxlen = (uint8_t)((76 - 1) / 3);
    count = *tmp2++;
    if ((index > count) || (count > 3))
    {
        return -DAR_OTHERS_ERROR;
    }

    if (index == 0)
    {
        *tmp1++ = TYPE_array;
        *tmp1++ = count;

        for (i = 0; i < count; i++)
        {
            *tmp1++ = TYPE_visible_string;
            len = (uint8_t)(tmp2[0] + 1u);

            if (len > maxlen)
            {
                return -DAR_OTHERS_ERROR;
            }

            ndv_memcopy(tmp1, tmp2, len);
            tmp1 += len;
            tmp2 += maxlen;
        }
    }
    else
    {
        tmp2 += (index - 1) * maxlen;
        *tmp1++ = TYPE_visible_string;
        len = (uint8_t)(tmp2[0] + 1u);

        if (len > maxlen)
        {
            return -DAR_OTHERS_ERROR;
        }

        ndv_memcopy(tmp1, tmp2, len);
        tmp1 += len;
    }

    len = tmp1 - tmp1_cache;



    ndv_memcopy(p, tmp1_cache, len);
    p += len;
    
    return (p-buf);
}


int get4300_para(void *instance, uint32_t id, uint8_t* buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint16_t idl=0, tmpid1;
    uint8_t j, i, tmpbuf[13] = {0}, num, Tnum;
    uint8_t* p = buf;
    int16_t ret;
    uint32_t addr = 0;
    
    idl = (uint16_t)(id & 0x0000FFFF);
    
    for(i=0; i< sizeof(get4300_table)/sizeof(general_get4); i++)
    {
        if(idl == get4300_table[i].oad)
        {
            if((idl == 0x0600) || (idl == 0x0601))
            {
                *p++ = TYPE_array;
                *p++ = 1;
            }
            *p++ = get4300_table[i].tag;
            if(get4300_table[i].tag == TYPE_visible_string)
            {
                *p++ = get4300_table[i].len;
            }
            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + get4300_table[i].s_index);
            nd_get_index_port(port, addr, p, get4300_table[i].len); 
            p = p + get4300_table[i].len;
            return (p-buf);
        }
    }
    
  
    if(idl == 0x0200)//设备描述符
    {
        *p++ = TYPE_visible_string;
        *p++ = 32;
        addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Device_descriptor);
        nd_get_index_port(port, addr, p, 32); 
        //num = p[0];
        p = p + 32;
        return (p-buf);
    }
    else if(idl == 0x0300)//版本信息
    {
        *p++ = TYPE_structure;
        *p++ = 6;
        Tnum = 6; // 6个成员
        tmpid1 = idl;
        for (j = 1; j < (Tnum + 1) ; j++)
        {
            for(i=0; i<sizeof(get4300_table)/sizeof(general_get4); i++)
            {
                if((tmpid1 + j) == get4300_table[i].oad)   
                {
                    *p++ = TYPE_visible_string;
                    *p++ = get4300_table[i].len;
                    addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + get4300_table[i].s_index);
                    nd_get_index_port(port, addr, p, get4300_table[i].len); 
                    p = p + get4300_table[i].len;
                }
            }
        }
        return (p-buf);
    }
    else if(idl == 0x0500)//子设备列表
    {
        *p++ = TYPE_array;
        *p++ = 0;
        return (p-buf);
    }
    else if((idl&0xFF00) == 0x0600)//协议列表
    {
        return  get_support_protocol_list(instance, id, buf);
    }
    else if(idl == 0x0A00)//上报通道
    {
        addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + Report_channel);
        ret = nd_get_index_port(port, addr, tmpbuf, 13); 
        num = tmpbuf[0];
        if (ret <= 0 || num > 3u)
        {
            num = 0;
        }
        
        *p++ = TYPE_array;
        *p++ = num;
        
        for (i = 0; i < num; i++)
        {
            *p++ = TYPE_OAD;
            mem_swap_cpy(p, &tmpbuf[4*i+1], 4);
            p += 4;
        }
        return (p-buf);
    }
    
    return -1;
}


int general_get_4_para(void *instance, uint32_t id, uint8_t* buf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint16_t oad,i;
    uint8_t attribute;
    uint8_t* p = buf;
    uint32_t addr=0;
    
    //事件用
    switch(id)
    {
        case 0x40132200: //编程前周休日时段表号
        {
            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + BeforSet_WeekTab);
            nd_get_index_port(port, addr, p, 2);
            p += 2;
            return (p-buf);
        }
            break;
        case 0x41122200: //编程前组合有功特征字
        {
            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + BeforSet_ActCom);
            nd_get_index_port(port, addr, p, 3);
            p += 3;
            return (p-buf);
        }
            break;
        default:
            break;
    }


    oad = (unsigned short)((id & 0xFFFF0000) >> 16);
    attribute = (unsigned char)((id & 0x0000FF00) >> 8);
    
    for(i=0; i<get4num; i++)
    {
        if((oad == general_get4_talble[i].oad) && (attribute == general_get4_talble[i].atr))
        {
            if(0x4401 == oad)   return -DAR_RW_REJECT;
            *p++ = general_get4_talble[i].tag;
            if((general_get4_talble[i].tag == TYPE_octet_string) || (general_get4_talble[i].tag == TYPE_visible_string))
            {
                *p++ = general_get4_talble[i].len;
            }
            else if(general_get4_talble[i].tag == TYPE_bit_string)
            {
                *p++ = general_get4_talble[i].len * 8;
            }
            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + general_get4_talble[i].s_index);
            nd_get_index_port(port, addr, p, general_get4_talble[i].len); 
            p = p + general_get4_talble[i].len;
            return (p-buf);
        }
    }
    return -1;
}

//读取应用语境 44000300
int apply_context_element_get(void *instance, uint8_t index, uint8_t* buf, stg698_connect_t *connect)
{
    uint8_t *p = buf;
	uint32_t data;

	switch (index)
	{
	case 0:
        *p++ = TYPE_long_unsigned;
        mem_swap_cpy(p, (uint8_t*)&connect->pro_ver, 2);//版本号
        p += 2;
		break;
	case 1:
    case 2:
    case 3:
        *p++ = TYPE_long_unsigned;   //最大 接收 apdu 尺寸
        mem_swap_cpy(p, (uint8_t*)&connect->client_apdu_size, 2);    
        p += 2;
		break;

	case 4:
        *p++ = TYPE_bit_string;
        *p++ = 0x40;
        //memcpy(p, messagebuf1, 8);
        ndv_memcopy(p, (uint8_t*)&connect->protocal_conformance, 8);//期望协议一致性块
        p = p + 8;
		break;
	case 5:
        *p++ = TYPE_bit_string;
        *p++ = 0x81;
        *p++ = 0x80;
        //memcpy(p, messagebuf2, 16);
        ndv_memcopy(p, (uint8_t*)&connect->function_conformance, 16);  //期望的功能一致性块 
        p = p + 16;
		break;
	case 6:
        *p++ = TYPE_double_long_unsigned;
        mem_swap_cpy(p, (uint8_t*)&connect->connect_time, 4);    //期望的应用连接超时时间 
        p += 4;
		break;
	default:
		break;
	}

	return (uint16_t)(p - buf);

}
