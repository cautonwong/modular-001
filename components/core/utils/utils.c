#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

#include "components/core/utils/utils.h"
#include "components/core/types/type_def.h"


/*
 * 日期合法性判定
 * */
int check_date(int year, int month, int day, int hour, int min, int sec)
{
	//0xFF:表示时间无效，控制下发参数（0x8105）的起始、结束时间会有FF数据下发
	if (year == 0xFFFF || month == 0xFF || day == 0xFF || hour == 0xFF || min == 0xFF || sec == 0xFF) {
		return 0;
	}
	if (year < 1900 || (unsigned)month - 1u > 11u || (unsigned)day - 1u > 30u
		|| (unsigned)hour > 23u || (unsigned)min > 59u || (unsigned)sec > 59u) {
		return -1;
	}
	return 0;
}


const unsigned int  DayTab[13] = { 0, 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };


uint8_t swap_byte_bit(uint8_t hex)
{
    uint8_t value = 0;

    for (uint8_t i = 0; i < 8; i++) {
        value = (uint8_t)((value << 1) | (hex & 1u));
        hex >>= 1;
    }
    return value;
}


/***********************************************************************/
/*  函数名称：BCD_BYTE                                                 */
/*  函数功能：将单字节BCD码转换为单字节HEX码                           */
/*  输入参数：BCD：单字节BCD码数据                                     */
/*  输出参数：单字节HEX码数据                                          */
/***********************************************************************/
unsigned char BCD_BYTE( unsigned char BCD )
{
    return bcd_to_hex(BCD);
}



unsigned char BYTE_BCD( unsigned char HEX )
{
	if( HEX > 99 )
		return 0x00;

	unsigned char q = HEX / 10;
	return (unsigned char)(q * 0x10 + (HEX - q * 10));
}

uint8_t bcd_to_hex(uint8_t bcd)
{
    uint8_t result;

    result  = bcd & 0x0F;                   /**< 个位 */
    bcd   >>= 4;
    result += bcd * 10;                     /**< 十位 */
    return result;                          /**< 返回结果 */
}


void bcd_to_hex_array(uint8_t *hexary, uint8_t *bcdary, uint32_t len)
{
    uint32_t i;

    for (i = 0; i < len; i++)
    {
        hexary[i] = bcd_to_hex(bcdary[i]);
    }
}




uint16_t word_bcd_to_hex(uint16_t bcd)
{
    Word16 *wd = (Word16 *)&bcd;            /**< 将要转化的内容分成两个字节 */
    uint16_t result;

    result = bcd_to_hex(wd->byte[0]);     /**< 个位和十位 */
    /*百位和千位 */
    result += ((uint16_t)bcd_to_hex(wd->byte[1])) * 100;
    return result;
}


uint32_t long_bcd_tohex(uint32_t bcd)
{
    Word32 *wd = (Word32 *)&bcd;            /* 将要转换的内容分成2个字 */
    uint32_t result;

    result = word_bcd_to_hex(wd->word[0]);      /* 个十百千万十万百万千万 */   
    result += word_bcd_to_hex(wd->word[1]) * 10000;
    return result;
}

bool Isbcddataarray(uint8_t *src, uint8_t len)
{
    return BCD_Check(src, len) == 0;
}
/************************************************************************/
const uint8_t  gui_HexVar[7] =
{
    0x00, 0x16, 0x32, 0x48, 0x64, 0x80, 0x96,
};

uint8_t bytehex_to_bcd(uint8_t hex)
{
    uint8_t t1, t2;

    if (hex > 99)                       /* 不要超过0x99,超过的请调用函数IntHexToBcd */
    {
        return 0x99;
    }

    t1 = hex & 0x0F;                    /**< 取低4位进行转换 */

    if (t1 > 9)                         /**< 判断低4位是否需要进位 */
    {
        t1 += 6;
    }

    t2 = hex >> 4;
    t2 = gui_HexVar[t2];                /**< 获取高四位对应的BCD码的数值 */

    hex = t1;
    t1  = (hex & 0x0F) + (t2 & 0x0F);   /**< 低四位 */
    t2  = (hex & 0xF0) + (t2 & 0xF0);   /**< 高四位 */

    if (t1 > 9)                         /**< 低四位的进位判断 */
    {
        t1 += 6;
    }

    return t1 + t2;                     /**< 返回转换好的结果 */
}


uint16_t shorthex_to_bcd(uint16_t hex)
{
    uint16_t result = 0;

    if (hex > 9999)
    {
        return 0x9999;
    }

    for (uint16_t shift = 0; shift < 16; shift += 4)
    {
        result = (uint16_t)(result | ((hex % 10) << shift));
        hex /= 10;
    }
    return result;
}
/***********************************************************************/
/*  函数名称：GetTotalDay                                              */
/*  函数功能：根据年月日计算总天数                                     */
/*  输入参数：Addr：年月日数据地址                                     */
/*  输出参数：总天数                                                   */
/***********************************************************************/
unsigned int GetTotalDay( unsigned char* Addr )
{
  	unsigned int Day,Mon,Year;

	Year= ( *(Addr+2) );
	Mon = ( *(Addr+1) );
	Day = ( *Addr );
	if( (Mon < 1) || (Mon > 12) )
		return 0;
	Day = Day + DayTab[Mon] + Year*365 + (Year>>2) + 1;
	if( ((Year&0x03) == 0) && (Mon <= 2) )
		Day--;
   	return Day;
}

/***********************************************************************/
/*  函数名称：GetWeek                                                  */
/*  函数功能：根据年月日计算周                                         */
/*  输入参数：Addr：年月日数据地址                                     */
/*  输出参数：周                                                       */
/***********************************************************************/
unsigned char GetWeek( unsigned char* Addr )
{
	unsigned char Week;

	Week = (unsigned char)(( GetTotalDay( Addr ) + 5 ) % 7);
	return Week;
}

void WORD_BCD2( unsigned char *BCD, unsigned int WORD )
{
	if( WORD > 9999 )
	{
		*BCD = 0x00;
		*(BCD+1) = 0x00;
		return;
	}

	*(BCD+1) = BYTE_BCD( (unsigned char)(WORD/100) );
	*BCD = BYTE_BCD( (unsigned char)(WORD%100) );
}


void HEX_BCD( unsigned char* BCD, unsigned long HEX )
{
	unsigned char i;

	if( HEX > 99999999 )
	{
		*BCD = 0x00;
		*(BCD+1) = 0x00;
		*(BCD+2) = 0x00;
		*(BCD+3) = 0x00;
	}
	else
	{
		for( i=0;i<4;i++ )
		{
			uint32_t low = HEX % 10u;
			HEX /= 10u;
			uint32_t high = HEX % 10u;
			HEX /= 10u;
			*BCD++ = (unsigned char)(low | (high << 4));
		}
	}
}


void HEX_BCD_Signed(int32_t hex , uint8_t *dest , uint8_t len)
{
    uint32_t ret=0;
    uint32_t tmp = 0;
    if(hex < 0)
    {
        hex = ~hex + 1;
        if((len>1)&&(len<5))
        {
            ret = 0x8000u << (8u * (len - 2u));
        }
    }
    HEX_BCD( (uint8_t *)&tmp, hex );
    ret |= tmp;
    ndv_memcopy(dest , (uint8_t*)&ret , len);
}


float bound_min_max(float val, float min, float max)
{
	if (val < min)
		return min;
	if (val > max)
		return max;
	return val;
}

/* Test for leap year. Nonzero if YEAR is a leap year (every 4 years,
 except every 100th isn't, and every 400th is). */
# define __isleap(year) \
 ((year) % 4 == 0 && ((year) % 100 != 0 || (year) % 400 == 0))

/* How many days come before each month (0-12).  */
static const uint16_t __mon_yday[2][13] = {
	/* Normal years.  */
	{0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365},
	/* Leap years.  */
	{0, 31, 60, 91, 121, 152, 182, 213, 244, 274, 305, 335, 366}
};

#define	SECS_PER_HOUR	(60 * 60)
#define	SECS_PER_DAY	(SECS_PER_HOUR * 24)


/**
 * Convert UNIX timestamp to date/time
 * Based on code from GNU C Library
 */
void date_from_timestamp(uint32_t timestamp, DateTimeT *date_time)
{
	int16_t days = (int16_t)(timestamp / SECS_PER_DAY);
	uint32_t rem = timestamp % SECS_PER_DAY;
	uint16_t y = 1970;
	uint16_t m = 11;

	date_time->hour = (uint8_t)(rem / SECS_PER_HOUR);
	rem %= SECS_PER_HOUR;
	date_time->min = (uint8_t)(rem / 60u);
	date_time->sec = (uint8_t)(rem % 60u);
	/* January 1, 1970 was a Thursday.  */
	date_time->wday = (uint8_t)((4 + days) % 7);

	while (days < 0) {
		y--;
		days += ((y & 3u) == 0u && y != 1900u) ? 366 : 365;
	}
	for (;;) {
		uint16_t year_days =
			((y & 3u) == 0u && y != 1900u) ? 366 : 365;
		if (days < year_days) {
			break;
		}
		days -= year_days;
		y++;
	}
	date_time->year = (uint8_t)(y - 1900);
	if (date_time->year != y - 1900) {
		return;
	}
	const uint16_t *ip =
		__mon_yday[(y & 3u) == 0u && y != 1900u ? 1 : 0];
	while (days < (uint16_t)ip[m]) {
		m--;
	}
	days -= ip[m];
	date_time->mon = (uint8_t)m;
	date_time->mday = (uint8_t)(days + 1);
}

uint16_t buf_to_uint16_msb(uint8_t* buf)
{
	return ((uint16_t)buf[0] << 8) + buf[1];
}

uint16_t buf_to_uint16_lsb(uint8_t *buf)
{
    uint16_t data = 0;

    data = ((uint16_t)buf[1] << 8) + buf[0];
    return data;
}

uint8_t uint16_to_buf_lsb(uint16_t data, uint8_t *buf)
{
    buf[0] = (uint8_t)data;
    buf[1] = (uint8_t)(data >> 8);
    return 2;
}

uint8_t uint16_to_buf_msb(uint16_t data, uint8_t *buf)
{
    buf[0] = (uint8_t)(data >> 8);
    buf[1] = (uint8_t)data;
    return 2;
}

uint32_t buf_to_uint32_msb(uint8_t* buf)
{
	return ((uint32_t)buf[0] << 24) + ((uint32_t)buf[1] << 16) + ((uint32_t)buf[2] << 8) + buf[3];
}

uint8_t uint32_to_buf_msb(uint32_t data, uint8_t* buf)
{
	buf[3] = (uint8_t)data;
	buf[2] = (uint8_t)(data >> 8);
	buf[1] = (uint8_t)(data >> 16);
	buf[0] = (uint8_t)(data >> 24);
	return 4;
}

uint8_t uint32_to_buf_lsb(uint32_t data, uint8_t* buf)
{
	buf[0] = (uint8_t)data;
	buf[1] = (uint8_t)(data >> 8);
	buf[2] = (uint8_t)(data >> 16);
	buf[3] = (uint8_t)(data >> 24);
	return 4;
}

uint32_t buf_to_uint32_lsb(uint8_t* buf)
{
	uint32_t data = 0;
	data = ((uint32_t)buf[3] << 24) +
		((uint32_t)buf[2] << 16) +
		((uint32_t)buf[1] << 8) +
		buf[0];
	return data;
}

void swap_buffer(uint8_t *buff, uint16_t length)
{
    uint8_t  uc_temp;
    uint16_t ui_len;

    // 交换的长度应该是所有数据的一半 
    for (ui_len = 0; ui_len < (length >> 1); ui_len++)
    {
        uc_temp = buff[ui_len];             

        buff[ui_len] = buff[length - ui_len - 1];
        buff[length - ui_len - 1] = uc_temp;
    }
}

void mem_swap_cpy(void* dest, void* src, unsigned short length)
{
	unsigned short i;
	unsigned char* ptrdest = (unsigned char*)dest, * ptrsrc = (unsigned char*)src;

	for (i = 0; i < length; i++)
	{
		*(ptrdest + i) = *(ptrsrc + length - 1 - i);
	}
}

void ndv_memcopy(void *tb, void *sb, uint16_t length)
{
    ndv_move_buffer((uint8_t *)sb, (uint8_t *)tb, length);
}
void ndv_move_buffer(uint8_t *sbuff, uint8_t *tbuff, uint16_t length)
{
    /* 先判断是否有正向移动重叠区域 */
    if ((sbuff < tbuff) && (sbuff + length > tbuff))
    {
        /* 有就从反向移动 */
        while (length != 0)                 /**< 根据长度进行移动 */
        {
            length--;
            tbuff[length] = sbuff[length];  /**< 移动 */
        }
    }
    else                                    /**< 其它情况进行正向移动 */
    {
        while (length != 0)
        {
            length--;
            *tbuff++ = *sbuff++;            /**< 移动 */
        }
    }
}

uint8_t mem_compare(void* data1, void* data2, uint16_t length)
{
	unsigned char* buff1;
	unsigned char* buff2;

	buff1 = (unsigned char*)data1;
	buff2 = (unsigned char*)data2;

	while (length > 0)
	{
		length--;

		if (*buff1 != *buff2)
		{
			if (*buff1 > *buff2)
			{
				return 1;
			}
			else
			{
				return 2;
			}
		}

		buff1++;
		buff2++;
	}

	return 0;
}

uint8_t BCD_Check( uint8_t* Addr, uint8_t Len )
{
	while( Len > 0 )
    {
	    if( (*Addr&0x0F) > 0x09 ) return 1;
	    if( (*Addr&0xF0) > 0x90 ) return 1;
	    Addr++;
	    Len--;
    }
	return 0;
}

static const uint16_t crc16_nibble[16] =
{
    0x0000, 0x1081, 0x2102, 0x3183, 0x4204, 0x5285, 0x6306, 0x7387,
    0x8408, 0x9489, 0xa50a, 0xb58b, 0xc60c, 0xd68d, 0xe70e, 0xf78f
};

static uint16_t crc16_byte(uint16_t cs, uint8_t byte)
{
    cs ^= byte;
    cs = (uint16_t)((cs >> 4) ^ crc16_nibble[cs & 0x0fu]);
    cs = (uint16_t)((cs >> 4) ^ crc16_nibble[cs & 0x0fu]);
    return cs;
}

uint16_t crc16(uint16_t init, uint8_t* buf, size_t len)
{
    uint16_t cs = init;/**<  0xffff; */

    while (len--)
    {
        cs = crc16_byte(cs, *buf++);
    }
    cs ^= 0xffff;
    return cs;
}

uint16_t nd_get_crc16(uint8_t* buf, size_t len)
{
    return crc16(0xffffu, buf, len);
}

uint16_t update_crc16(uint16_t init, uint8_t byte)
{
    uint16_t cs = init;/**<  0xffff; */

    cs = crc16_byte(cs, byte);
    //cs ^= 0xffff;

    return cs;
}




const uint16_t CODE CrcTab16_mode2[256]=
{
    0x0000, 0xC0C1, 0xC181, 0x0140, 0xC301, 0x03C0, 0x0280, 0xC241,
    0xC601, 0x06C0, 0x0780, 0xC741, 0x0500, 0xC5C1, 0xC481, 0x0440,
    0xCC01, 0x0CC0, 0x0D80, 0xCD41, 0x0F00, 0xCFC1, 0xCE81, 0x0E40,
    0x0A00, 0xCAC1, 0xCB81, 0x0B40, 0xC901, 0x09C0, 0x0880, 0xC841,
    0xD801, 0x18C0, 0x1980, 0xD941, 0x1B00, 0xDBC1, 0xDA81, 0x1A40,
    0x1E00, 0xDEC1, 0xDF81, 0x1F40, 0xDD01, 0x1DC0, 0x1C80, 0xDC41,
    0x1400, 0xD4C1, 0xD581, 0x1540, 0xD701, 0x17C0, 0x1680, 0xD641,
    0xD201, 0x12C0, 0x1380, 0xD341, 0x1100, 0xD1C1, 0xD081, 0x1040,
    0xF001, 0x30C0, 0x3180, 0xF141, 0x3300, 0xF3C1, 0xF281, 0x3240,
    0x3600, 0xF6C1, 0xF781, 0x3740, 0xF501, 0x35C0, 0x3480, 0xF441,
    0x3C00, 0xFCC1, 0xFD81, 0x3D40, 0xFF01, 0x3FC0, 0x3E80, 0xFE41,
    0xFA01, 0x3AC0, 0x3B80, 0xFB41, 0x3900, 0xF9C1, 0xF881, 0x3840,
    0x2800, 0xE8C1, 0xE981, 0x2940, 0xEB01, 0x2BC0, 0x2A80, 0xEA41,
    0xEE01, 0x2EC0, 0x2F80, 0xEF41, 0x2D00, 0xEDC1, 0xEC81, 0x2C40,
    0xE401, 0x24C0, 0x2580, 0xE541, 0x2700, 0xE7C1, 0xE681, 0x2640,
    0x2200, 0xE2C1, 0xE381, 0x2340, 0xE101, 0x21C0, 0x2080, 0xE041,
    0xA001, 0x60C0, 0x6180, 0xA141, 0x6300, 0xA3C1, 0xA281, 0x6240,
    0x6600, 0xA6C1, 0xA781, 0x6740, 0xA501, 0x65C0, 0x6480, 0xA441,
    0x6C00, 0xACC1, 0xAD81, 0x6D40, 0xAF01, 0x6FC0, 0x6E80, 0xAE41,
    0xAA01, 0x6AC0, 0x6B80, 0xAB41, 0x6900, 0xA9C1, 0xA881, 0x6840,
    0x7800, 0xB8C1, 0xB981, 0x7940, 0xBB01, 0x7BC0, 0x7A80, 0xBA41,
    0xBE01, 0x7EC0, 0x7F80, 0xBF41, 0x7D00, 0xBDC1, 0xBC81, 0x7C40,
    0xB401, 0x74C0, 0x7580, 0xB541, 0x7700, 0xB7C1, 0xB681, 0x7640,
    0x7200, 0xB2C1, 0xB381, 0x7340, 0xB101, 0x71C0, 0x7080, 0xB041,
    0x5000, 0x90C1, 0x9181, 0x5140, 0x9301, 0x53C0, 0x5280, 0x9241,
    0x9601, 0x56C0, 0x5780, 0x9741, 0x5500, 0x95C1, 0x9481, 0x5440,
    0x9C01, 0x5CC0, 0x5D80, 0x9D41, 0x5F00, 0x9FC1, 0x9E81, 0x5E40,
    0x5A00, 0x9AC1, 0x9B81, 0x5B40, 0x9901, 0x59C0, 0x5880, 0x9841,
    0x8801, 0x48C0, 0x4980, 0x8941, 0x4B00, 0x8BC1, 0x8A81, 0x4A40,
    0x4E00, 0x8EC1, 0x8F81, 0x4F40, 0x8D01, 0x4DC0, 0x4C80, 0x8C41,
    0x4400, 0x84C1, 0x8581, 0x4540, 0x8701, 0x47C0, 0x4680, 0x8641,
    0x8201, 0x42C0, 0x4380, 0x8341, 0x4100, 0x81C1, 0x8081, 0x4040
};

uint16_t GetCRC16_mode2( uint8_t *ucPtr, uint16_t uiLen, uint16_t uiCrc)
{
    uint16_t i, index;
  
    index = 0;
    for ( i = 0; i < uiLen; ++i,++ucPtr )
    {
        index= ( (uiCrc & 0x00ff) ^ ((*ucPtr)  & 0x00ff) );
        uiCrc= ( ( uiCrc>>8 ) & 0x00ff ) ^ ( CrcTab16_mode2[index] );
    }
    return ( uiCrc );
}





