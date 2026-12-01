#include <stdbool.h>
#include "fr_698.h"
#include "fr_698_internal.h"
#include "fr_axdr_codec.h"
#include "domain/common/time_format.h"
#include "components/core/types/utils.h"
#include <string.h>




/* Bytes received but not parsed yet. Bounds every A-XDR read on the APDU. */
uint16_t fr_698_rx_remaining(const struct context_698_t *ctx)
{
    if (ctx->apdu_rx_offset >= ctx->apdu_rx_len)
    {
        return 0;
    }
    return (uint16_t)(ctx->apdu_rx_len - ctx->apdu_rx_offset);
}

/* axdr_get_len reads a component tag before the payload. Parse a stack copy
 * so the received APDU stays read-only. */
static uint16_t record_component_len(const uint8_t *data, uint16_t remaining,
                                     uint8_t tag)
{
    uint8_t buf[64];
    uint16_t take = remaining < (uint16_t)(sizeof(buf) - 1)
                    ? remaining : (uint16_t)(sizeof(buf) - 1);

    buf[0] = tag;
    memcpy(buf + 1, data, take);
    return axdr_get_len(buf, (uint16_t)(take + 1));
}

uint16_t axdr_record_len_get(uint8_t *data, uint16_t remaining,
                             uint16_t *rsdLen, uint16_t *rcsdLen)
{
    uint8_t *p = data;
    uint16_t len;

    len = record_component_len(p, remaining, TYPE_RSD);
    if (len == 0 || len > remaining)
    {
        return 0;
    }
    p += len;
    remaining = (uint16_t)(remaining - len);
    if (rsdLen != NULL)
    {
        *rsdLen = len;
    }

    len = record_component_len(p, remaining, TYPE_RCSD);
    if (len == 0)
    {
        return 0;
    }
    p += len;

    if (rcsdLen != NULL)
    {
        *rcsdLen = len;
    }
    return (uint16_t)(p - data);
}

uint16_t get_octet_string(struct context_698_t* ctx, uint16_t *offset, uint16_t *len_len)
{
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    uint16_t len = 0;
    *len_len = axdr_decode(TYPE_octet_string, apdu_rx+ctx->apdu_rx_offset, &len);
    ctx->apdu_rx_offset += *len_len;
    *offset = ctx->apdu_rx_offset;
    ctx->apdu_rx_offset += len;
    return len;
}






/////////////////////////////////////////////////
/////////////////////////////////////////////////
//GS   暂存

uint32_t datetimes_to_second(struct data_time_s_t* dt)
{
    struct tm time;

    time.tm_sec = dt->second;
    time.tm_min = dt->minute;
    time.tm_hour = dt->hour;
    time.tm_mday = dt->day;
    time.tm_mon = dt->month - 1;
    time.tm_year = (uint8_t)(dt->year - 1900);

    return rtc_mktime(&time);
}

//year, month, day, hour, minute, secon
uint32_t dt_buf_to_second(uint8_t* dt)
{
    uint16_t year;
    struct tm time;


    year = buf_to_uint16_msb(dt);
    dt += 2;

    time.tm_year = (uint8_t)(year  - 1900);
    time.tm_mon = (*dt++)-1;
    time.tm_mday = *dt++;
    time.tm_hour = *dt++;
    time.tm_min = *dt++;
    time.tm_sec = *dt++;

    return rtc_mktime(&time);
}

//year, month, day, hour, minute, secon
int second_to_dt_buf(uint32_t timesec, uint8_t* dt)
{
    uint8_t* p = dt;
    uint16_t year_temp;
    struct tm time;

    rtc_localtime(timesec, &time);

    year_temp = (time.tm_year + 1900);

    p += uint16_to_buf_msb(year_temp, p);
    *p++ = (uint8_t)time.tm_mon + 1;
    *p++ = (uint8_t)time.tm_mday;
    *p++ = (uint8_t)time.tm_hour;
    *p++ = (uint8_t)time.tm_min;
    *p++ = (uint8_t)time.tm_sec;

    return (p - dt);
}

//year, month, day, hour, minute, secon
uint32_t dt_buf_to_month(uint8_t* dt)
{
    uint16_t time[2];
    uint16_t year;
    uint32_t month;

    year = buf_to_uint16_msb(dt);
    dt += 2;

    time[1] = (year - 2000);
    time[0] = *dt++;
    month = time[1] * 12;
    month += time[0];

    return month;
}

//698格式 不带tag 判断合法性 YYYY MM DD hh mm ss  7 字节
uint8_t check_698DateTime_valid(const uint8_t *p)
{
    uint16_t year2 = 0;
    uint8_t timer[6] = {0};

    mem_swap_cpy((uint8_t*)&year2, (void *)p, 2);
    year2 = year2 - 2000;
    timer[0] = *(p+3); //day
    timer[1] = *(p+2); //month
    timer[2] = (uint8_t)year2;
    timer[3] = *(p+4);  //hour
    timer[4] = *(p+5);  //min
    timer[5] = *(p+6);  //sec
    
    if(Date_Format_Check(timer))  return false;
    if(Time_Format_Check(&timer[3])) return false;

    return true;
}

