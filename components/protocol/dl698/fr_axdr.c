#include <stdbool.h>
#include "fr_698.h"
#include "fr_698_internal.h"
#include "fr_axdr_codec.h"
#include "components/core/fifo/fifo.h"
#include "components/core/ports/pipeline_view.h"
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

// 方法1 事件rsd解析
static int decode_rsd_event_selector_1(void * instance, void * pipeline, uint32_t, struct rsd_info_t* rsd_info)
{
    (void)instance;
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint8_t* p = ctx->apdu_cache; //当临时缓存
    uint32_t rsd_oad = 0;
    uint16_t data_len = 0;
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    uint16_t rx_offset_cache = 0;

    
    memcpy(p, apdu_rx + ctx->apdu_rx_offset, 4);
    ctx->apdu_rx_offset += 4;
    rsd_oad = buf_to_uint32_msb(p);
    
    rx_offset_cache = ctx->apdu_rx_offset;
    data_len = axdr_get_len(apdu_rx + ctx->apdu_rx_offset,
                            fr_698_rx_remaining(ctx));
    if (data_len == 0)
    {
        return 0;
    }
    rx_offset_cache += data_len;
    switch (rsd_oad)
    {
    case 0x201e0200: // 事件发生时间
    case 0x20200200: // 事件结束时间 
        *p = apdu_rx[ctx->apdu_rx_offset++];
        //(*p != TYPE_date_time_s)
        if (((*p) != TYPE_date_time_s) || (false == check_698DateTime_valid(&apdu_rx[ctx->apdu_rx_offset])))
        {
            ctx->apdu_rx_offset = rx_offset_cache;
            return 0;//DAR_TYPE_NOT_MATCH;
        }
        rsd_info->start_mark = dt_buf_to_second(apdu_rx + ctx->apdu_rx_offset);
        ctx->apdu_rx_offset += 7;
        rsd_info->end_mark = rsd_info->start_mark;

        if (rsd_oad == 0x201e0200)
        {
            rsd_info->mode = 2;
        }
        else
        {
            rsd_info->mode = 3; 
        }
        break;

    case 0x20220200: //事件记录序号
        *p = apdu_rx[ctx->apdu_rx_offset++];
        if (*p != TYPE_double_long_unsigned)
        {
            ctx->apdu_rx_offset = rx_offset_cache;
            return 0;//DAR_TYPE_NOT_MATCH;

        }

        rsd_info->start_mark = buf_to_uint32_msb(apdu_rx + ctx->apdu_rx_offset);
        ctx->apdu_rx_offset += 4;
        rsd_info->end_mark = rsd_info->start_mark;
        rsd_info->mode = 1;
        break;

    default:
        ctx->apdu_rx_offset += data_len;
        return 0;
    }

    return (1);
}
// 非周期性冻结判断
static uint8_t frz_non_period_type_judge(uint16_t oi)
{

    if ((oi <= 0x5007) && (oi >= 0x5001) && (oi != 0x5005))
    {
        return 0;   //周期性冻结
    }

    return 1;        //非周期性冻结
}
//周期性冻结(除去月冻结) 用方法1 时间点筛选时 给予时间点开始再加一个周期的时间范围搜索
static int frz_selector_1_add_period(void * instance, void * pipeline, uint32_t oad, struct rsd_info_t* rsd_info)
{
    uint16_t frz_oi = (uint16_t)((oad & 0xFFFF0000) >> 16);

    (void)instance;
    (void)pipeline;

    //判断是否为周期冻结
    if ((1 == frz_non_period_type_judge(frz_oi)) || (frz_oi == 0x5006))
    {
        return -DAR_TYPE_NOT_MATCH;
    }

    rsd_info->end_mark = 0xFFFFFFFF;
    return 1;
}

static int decode_rsd_freeze_selector_1(void * instance, void * pipeline, uint32_t oad,  struct rsd_info_t* rsd_info)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    uint8_t* p = ctx->apdu_cache; //当临时缓存
    uint32_t rsd_oad;
    uint16_t data_len = 0;
    uint16_t rx_offset_cache = 0;

    memcpy(p, apdu_rx + ctx->apdu_rx_offset, 4);
    ctx->apdu_rx_offset += 4;
    rsd_oad = buf_to_uint32_msb(p);

    rx_offset_cache = ctx->apdu_rx_offset;
    data_len = axdr_get_len(apdu_rx + ctx->apdu_rx_offset,
                            fr_698_rx_remaining(ctx));
    if (data_len == 0)
    {
        return 0;
    }
    rx_offset_cache += data_len;
    
    switch (rsd_oad)
    {
    case 0x20210200: // 冻结时间    
        *p = apdu_rx[ctx->apdu_rx_offset++];
        if (((*p) != TYPE_date_time_s) || (false == check_698DateTime_valid(&apdu_rx[ctx->apdu_rx_offset])))
        {
            ctx->apdu_rx_offset = rx_offset_cache;
            return 0;//DAR_TYPE_NOT_MATCH;
        }

        rsd_info->start_mark = dt_buf_to_second(apdu_rx + ctx->apdu_rx_offset);
        ctx->apdu_rx_offset += 7;
        rsd_info->end_mark = rsd_info->start_mark;
        rsd_info->mode = 2;
        frz_selector_1_add_period(instance,pipeline,oad, rsd_info);
        break;

    case 0x20230200: // 冻结记录序号
        *p = apdu_rx[ctx->apdu_rx_offset++];
        if (*p != TYPE_double_long_unsigned)
        {
            ctx->apdu_rx_offset = rx_offset_cache;
            return 0;//-DAR_TYPE_NOT_MATCH;
        }
        rsd_info->start_mark = buf_to_uint32_msb(apdu_rx + ctx->apdu_rx_offset);
        ctx->apdu_rx_offset += 4;
        rsd_info->end_mark = rsd_info->start_mark;
        rsd_info->mode = 1;
        break;

    default:
        ctx->apdu_rx_offset += data_len;
        return 0;
    }

    return (1);
}

static int decode_rsd_freeze_selector_2(void * instance, void * pipeline, uint32_t oad, struct rsd_info_t* rsd_info)
{
    (void)instance;
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    uint8_t* p = ctx->apdu_cache;//当临时缓存
    uint16_t value;
    uint32_t rsd_oad;
    uint16_t oi = get_OAD_OI(oad);
    uint16_t data_len = 0;
    uint16_t rx_offset_cache = 0;
    uint16_t remain = 0, item_len = 0;

    rsd_oad = buf_to_uint32_msb(&apdu_rx[ctx->apdu_rx_offset]);
    ctx->apdu_rx_offset += 4;

    rx_offset_cache = ctx->apdu_rx_offset;
    remain = fr_698_rx_remaining(ctx);
    data_len = axdr_get_len(apdu_rx + ctx->apdu_rx_offset, remain);
    if (data_len == 0)
    {
        return 0;
    }
    remain = (uint16_t)(remain - data_len);
    item_len = axdr_get_len(apdu_rx + ctx->apdu_rx_offset + data_len, remain);
    if (item_len == 0)
    {
        return 0;
    }
    data_len = (uint16_t)(data_len + item_len);
    remain = (uint16_t)(remain - item_len);
    item_len = axdr_get_len(apdu_rx + ctx->apdu_rx_offset + data_len, remain);
    if (item_len == 0)
    {
        return 0;
    }
    data_len = (uint16_t)(data_len + item_len);
    rx_offset_cache += data_len;
    
    switch (rsd_oad)
    {
    case 0x20210200: // 冻结时间   
        *p = apdu_rx[ctx->apdu_rx_offset++];
        if (((*p) != TYPE_date_time_s) || (false == check_698DateTime_valid(&apdu_rx[ctx->apdu_rx_offset])))
        {
            ctx->apdu_rx_offset = rx_offset_cache;
            return 0;//DAR_TYPE_NOT_MATCH;
        }
        rsd_info->start_mark = dt_buf_to_second(apdu_rx + ctx->apdu_rx_offset);
        ctx->apdu_rx_offset += 7;

        *p = apdu_rx[ctx->apdu_rx_offset++];
        if (((*p) != TYPE_date_time_s) || (false == check_698DateTime_valid(&apdu_rx[ctx->apdu_rx_offset])))
        {
            ctx->apdu_rx_offset = rx_offset_cache;
            return 0;//DAR_TYPE_NOT_MATCH;
        }
        
        rsd_info->end_mark = dt_buf_to_second(apdu_rx + ctx->apdu_rx_offset);
        ctx->apdu_rx_offset += 7;
        
        // 协议搜索范围前闭后开 ，表内部读取驱动为前闭后闭 
        if ((rsd_info->start_mark == 0) && (rsd_info->end_mark == 0))
        {
            rsd_info->start_mark = 1; 
        }
        if (rsd_info->end_mark > 0)
        {
            rsd_info->end_mark--;
        }

        //fifoBuf_getDataPeek(fifo, p, 4);
        memcpy(p, apdu_rx + ctx->apdu_rx_offset, 4);
        
        if (*p != TYPE_null)
        {
            //周期性冻结  间隔必须与冻结周期单位一致,否则返回 DAR=3
            if ((oi <= 0x5007) && (oi >= 0x5001) && (oi != 0x5005))
            {
                //只支持秒，分，时，日, 月 间隔
                if ((p[0] != TYPE_TI) || (p[1] > 5))
                {
                    ctx->apdu_rx_offset = rx_offset_cache;
                    return 0;//DAR_TYPE_NOT_MATCH;
                }

                //只有冻结支持冻结间隔搜索
                if ((oi < 0x5000) || (oi > 0x5011))
                {
                    ctx->apdu_rx_offset = rx_offset_cache;
                    return 0;//DAR_TYPE_NOT_MATCH;
                }
                
                p++;
                value = buf_to_uint16_msb(p + 1);

                if (!(((p[0] == 1) && (oi == 0x5002)) || ((p[0] == 2) && (oi == 0x5003))
                    || ((p[0] == 3) && (oi == 0x5004)) || ((p[0] == 4) && (oi == 0x5006))
                    || ((p[0] == 0) && (oi == 0x5001)) || ((p[0] == 5) && (oi == 0x5007))))
                {
                    ctx->apdu_rx_offset = rx_offset_cache;
                    return 0;//DAR_TYPE_NOT_MATCH;
                }

                rsd_info->interval = nd_dl698_ti_to_second(*p, value);
                rsd_info->interval_special = 0;
                if ((p[0] == 4) && (oi == 0x5006) && (value != 0))    //月冻结月间隔特殊处理
                {
                    rsd_info->interval_special = value;
                }
            }
            else
            {
                rsd_info->interval = 0;
                rsd_info->interval_special = 0;
            }

            //fifoBuf_getData(fifo, p, 3); // 剪切3个字节
            //memcpy(p, apdu_rx + ctx->apdu_rx_offset, 3);
            ctx->apdu_rx_offset += 3;
        }

        //fifoBuf_getData(fifo, p, 1);// 剪切1个字节
        //*p = apdu_rx[ctx->apdu_rx_offset++];
        ctx->apdu_rx_offset++;//

        rsd_info->mode = 2;
        break;

    case 0x20230200: // 冻结记录序号     selector_2_seq()
        *p = apdu_rx[ctx->apdu_rx_offset++];
        if (*p != TYPE_double_long_unsigned)
        {
            ctx->apdu_rx_offset = rx_offset_cache;
            return 0;//DAR_TYPE_NOT_MATCH;
        }
        
        rsd_info->start_mark = buf_to_uint32_msb(apdu_rx + ctx->apdu_rx_offset);
        ctx->apdu_rx_offset += 4;
        
        *p = apdu_rx[ctx->apdu_rx_offset++];
        if (*p != TYPE_double_long_unsigned)
        {
            ctx->apdu_rx_offset = rx_offset_cache;
            return 0;//DAR_TYPE_NOT_MATCH;
        }

        rsd_info->end_mark = buf_to_uint32_msb(apdu_rx + ctx->apdu_rx_offset);
        ctx->apdu_rx_offset += 4;
        
        if ((rsd_info->start_mark == 0) && (rsd_info->end_mark == 0))
        {
            rsd_info->start_mark = 1;
        }
        if (rsd_info->end_mark > 0)
        {
            rsd_info->end_mark--;
        }

        *p = apdu_rx[ctx->apdu_rx_offset++];
        if (*p != TYPE_null)
        {
            if (*p != TYPE_double_long_unsigned)
            {
                ctx->apdu_rx_offset = rx_offset_cache;
                return 0;//DAR_TYPE_NOT_MATCH;
            }
            rsd_info->interval = buf_to_uint32_msb(apdu_rx + ctx->apdu_rx_offset);
            ctx->apdu_rx_offset += 4;
        }

        rsd_info->mode = 1;

        break;

    default:
        ctx->apdu_rx_offset += data_len;
        return 0;
    }

    return (1);
}

static int decode_rsd_event_selector_2(void * instance, void * pipeline, uint32_t, struct rsd_info_t* rsd_info)
{
    (void)instance;
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    uint8_t* p = ctx->apdu_cache; //当临时缓存

    uint16_t value=0, data_len = 0;
    uint32_t rsd_oad = 0;
    uint16_t rx_offset_cache = 0;
    uint16_t remain = 0, item_len = 0;

    
    memcpy(p, apdu_rx + ctx->apdu_rx_offset, 4);
    ctx->apdu_rx_offset += 4;    
    rsd_oad = buf_to_uint32_msb(p);

    rx_offset_cache = ctx->apdu_rx_offset;
    remain = fr_698_rx_remaining(ctx);
    data_len = axdr_get_len(apdu_rx + ctx->apdu_rx_offset, remain);
    if (data_len == 0)
    {
        return 0;
    }
    remain = (uint16_t)(remain - data_len);
    item_len = axdr_get_len(apdu_rx + ctx->apdu_rx_offset + data_len, remain);
    if (item_len == 0)
    {
        return 0;
    }
    data_len = (uint16_t)(data_len + item_len);
    remain = (uint16_t)(remain - item_len);
    item_len = axdr_get_len(apdu_rx + ctx->apdu_rx_offset + data_len, remain);
    if (item_len == 0)
    {
        return 0;
    }
    data_len = (uint16_t)(data_len + item_len);
    rx_offset_cache += data_len;
    
    switch (rsd_oad)
    {
    case 0x201e0200: // 事件发生时间
    case 0x20200200: // 事件结束时间 
        *p = apdu_rx[ctx->apdu_rx_offset++];
        if (((*p) != TYPE_date_time_s) || (false == check_698DateTime_valid(&apdu_rx[ctx->apdu_rx_offset])))
        {
            ctx->apdu_rx_offset = rx_offset_cache;
            return 0;//DAR_TYPE_NOT_MATCH;
        }
        rsd_info->start_mark = dt_buf_to_second(apdu_rx+ctx->apdu_rx_offset);
        ctx->apdu_rx_offset += 7;  
    
        *p = apdu_rx[ctx->apdu_rx_offset++];
        if (((*p) != TYPE_date_time_s) || (false == check_698DateTime_valid(&apdu_rx[ctx->apdu_rx_offset])))
        {
            ctx->apdu_rx_offset = rx_offset_cache;
            return 0;//DAR_TYPE_NOT_MATCH;
        }

        rsd_info->end_mark = dt_buf_to_second(apdu_rx+ctx->apdu_rx_offset);
        ctx->apdu_rx_offset += 7;  

        // 协议搜索范围前闭后开 ，表内部读取驱动为前闭后闭 
        if ((rsd_info->start_mark == 0) && (rsd_info->end_mark == 0))
        {
            rsd_info->start_mark = 1;
        }
        if (rsd_info->end_mark > 0)
        {
            rsd_info->end_mark--;
        }
        
        memcpy(p, apdu_rx + ctx->apdu_rx_offset, 4);
        
        if (*p != TYPE_null)
        {
            //只支持秒，分，时，日间隔
            if ((p[0] != TYPE_TI) || (p[1] > 5))
            {
                //ctx->apdu_rx_offset = rx_offset_cache;
                //return -DAR_TYPE_NOT_MATCH;
            }

            p++;
            value = buf_to_uint16_msb(p + 1);

            if ((p[0] == 4 || p[0] == 5) && (value != 0))
            {
                //ctx->apdu_rx_offset = rx_offset_cache;
                //return -DAR_TYPE_NOT_MATCH;
            }

            rsd_info->interval = nd_dl698_ti_to_second(*p, value);
            memcpy(p, apdu_rx + ctx->apdu_rx_offset, 3);
            ctx->apdu_rx_offset += 4;
        }
        else
        {
            ctx->apdu_rx_offset += 1;
        }

        rsd_info->mode = 2;

        if (rsd_oad == 0x20200200)
        {
            rsd_info->mode = 3;
        }

        break;

    case 0x20220200: // 事件记录序号 
        *p = apdu_rx[ctx->apdu_rx_offset++];
        if (*p != TYPE_double_long_unsigned)
        {
            ctx->apdu_rx_offset = rx_offset_cache;
            return 0;//DAR_TYPE_NOT_MATCH;
        }

        rsd_info->start_mark = buf_to_uint32_msb(apdu_rx + ctx->apdu_rx_offset);
        ctx->apdu_rx_offset += 4;

        *p = apdu_rx[ctx->apdu_rx_offset++];
        if (*p != TYPE_double_long_unsigned)
        {
            ctx->apdu_rx_offset = rx_offset_cache;
            return 0;//DAR_TYPE_NOT_MATCH;
        }

        rsd_info->end_mark = buf_to_uint32_msb(apdu_rx + ctx->apdu_rx_offset);
        ctx->apdu_rx_offset += 4;

        if ((rsd_info->start_mark == 0) && (rsd_info->end_mark == 0))
        {
            rsd_info->start_mark = 1;
        }
        if (rsd_info->end_mark > 0)
        {
            rsd_info->end_mark--;
        }

        *p = apdu_rx[ctx->apdu_rx_offset++];
        if (*p != TYPE_null)
        {
            if (*p != TYPE_double_long_unsigned)
            {
                ctx->apdu_rx_offset = rx_offset_cache;
                return 0;//DAR_TYPE_NOT_MATCH;
            }

            rsd_info->interval = buf_to_uint32_msb(apdu_rx + ctx->apdu_rx_offset);
            ctx->apdu_rx_offset += 4;
        }

        rsd_info->mode = 1;

        break;


    default:
        ctx->apdu_rx_offset += data_len;
        return 0;
    }

    return (1);
}

static int decode_rsd_selector_9(void * instance, void * pipeline, uint32_t, struct rsd_info_t* rsd_info)
{
    (void)instance;
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    uint8_t* p = ctx->apdu_cache; //当临时缓存

    *p = apdu_rx[ctx->apdu_rx_offset++];
    rsd_info->last_no = *p;

    rsd_info->start_mark = 0;
    rsd_info->end_mark = 0xffffffffU;
    rsd_info->mode = 0;

    return (1);
}

//rsd 解析
int rsd_decode(void * instance, void * pipeline, uint32_t oad, struct rsd_info_t* rsd_info)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    uint8_t* p = ctx->apdu_cache; //当临时缓存
    int ret = -DAR_RW_REJECT; //0;
    uint8_t oad_type = (uint8_t)(oad>>28);

    memset((uint8_t *)rsd_info, 0, sizeof(struct rsd_info_t));
    *p = apdu_rx[ctx->apdu_rx_offset++];
    rsd_info->select = *p;

    switch (rsd_info->select)
    {

    case 0: // NULL

        break;

    case 1: 
        // 周期性冻结方法1 需至少多搜索一个周期  // 待添加
        if (oad_type == 5)// 冻结
        {
            ret = decode_rsd_freeze_selector_1(instance, pipeline, oad, rsd_info);
        }
        else // 事件
        {
            ret = decode_rsd_event_selector_1(instance, pipeline, oad, rsd_info);
        }
        break;

    case 2: 
        if (oad_type == 5)
        {
            ret = decode_rsd_freeze_selector_2(instance, pipeline, oad, rsd_info);
        }
        else
        {
            ret = decode_rsd_event_selector_2(instance, pipeline, oad, rsd_info);
        }
        break;

    case 9: 
        ret = decode_rsd_selector_9(instance, pipeline, oad, rsd_info);
        break;

    default:
        break;
    }


    return ret;
}

//rcsd 解析   到rcsd_list[]. 第一个元素为 rcsd个数
int rcsd_decode(void * instance, void * pipeline, uint32_t oad,  uint32_t *rcsd_list)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    struct fifo_t* cache = ctx->apdu;
    uint8_t* p = cache->buf_ptr;
    uint8_t i,schemNo=0xFF;
    //int ret;

    //RCSD 个数
    rcsd_list[0] = apdu_rx[ctx->apdu_rx_offset++];

    if (rcsd_list[0] > REQ_RCSD_MAXNUM) // 请求的rcsd个数超出，返回错误 
    {
        p[cache->wr++] = 0x00; //rcsd 补0 
        return -DAR_RW_REJECT;
    }
    else // 赋值rcsd  
    {
        if (rcsd_list[0] == 0) //全选
        {
            if(0x50020200 == oad)
            {
                p[cache->wr++] = 0x00; //rcsd 补0 
                return -DAR_RW_REJECT;
            }
            get_capture_list(instance, oad, rcsd_list, 3);

            p[cache->wr++] = rcsd_list[0];
            for (i = 0; i < rcsd_list[0]; i++)
            {
                p[cache->wr++] = 0; // rcsd:oad
                uint32_to_buf_msb(rcsd_list[1 + i], &p[cache->wr]);
                cache->wr += 4;
            }
        }
        else
        {
            p[cache->wr++] = rcsd_list[0];
            
            schemNo = 0xFF;
            
            for (i = 0; i < rcsd_list[0]; i++)
            {
                p[cache->wr++] = apdu_rx[ctx->apdu_rx_offset++]; // csd
                memcpy(p + cache->wr, apdu_rx + ctx->apdu_rx_offset, 4);
                ctx->apdu_rx_offset += 4;    
                rcsd_list[1 + i] = buf_to_uint32_msb(&p[cache->wr]);
                cache->wr += 4;

                if ((oad&0xFFFF0000) == 0x50020000)
                {
                    if ((schemNo == 0xFF) && (0x20210200 !=( rcsd_list[1 + i])) && (0x20230200 !=( rcsd_list[1 + i])))
                    {
                        schemNo = get_OAD_Schem( rcsd_list[1 + i]);
                    }
                    
                    if ((schemNo == 0xFF) && ((uint32_t)(i+1) == rcsd_list[0]))
                    {
                        schemNo = get_OAD_Schem( rcsd_list[1 + i]);
                    }
                    
                    if ((schemNo != 0xFF)&&(schemNo != get_OAD_Schem( rcsd_list[1 + i]))&& (0x20210200 !=( rcsd_list[1 + i])) && (0x20230200 !=( rcsd_list[1 + i]))) 
                    {
                        schemNo = 0x55;
                    }

                }
                
            }
            
            if (schemNo == 0x55)
            {
                return -DAR_RW_REJECT;
            }
        }
    }
    
    return 1;
}


//协议筛选该条记录是否符合检索时间区间或时间点，主要用于非周期性的时间检索
//入参src:记录内容            non_period
//0: 不满足检索范围的
//1: 方法1按时间检索条件满足
//2: 方法2按时间检索条件满足,或无需协议层筛选的都返回2; 
uint8_t select_record_time_check(uint8_t *src, uint8_t non_period, struct rsd_info_t *rsd_info)
{
uint8_t *p, v;
    uint16_t selec_mode;
    uint32_t row_start, row_end, cur_data;

    if (!non_period)
    {
        return 2; 
    }

    if ((rsd_info->mode != 2) && (rsd_info->mode != 3))
    {
         return 2; 
    }

    p = src;
    selec_mode = rsd_info->mode;
    row_start = rsd_info->start_mark;
    row_end = rsd_info->end_mark;

    v = 0;

    (selec_mode == 2)?(p += 6):(p += 11);  //发生时间或结束时间

    cur_data = buf_to_uint32_msb(p);

    if ((rsd_info->select == 1) && (cur_data == row_start) && (cur_data == row_end))
    {
        v = 1;
    }     
    if ((rsd_info->select == 2) && (cur_data >= row_start) && (cur_data <= row_end))
    {
        v = 2;
    }


    return v;

}

//获取间隔搜索的基值
uint32_t get_interval_basic_value(uint8_t *src, struct rsd_info_t *rsd_info)
{
uint8_t *p;
    uint32_t value = 0xffffffffU;

    p = src;

    switch (rsd_info->mode)
    {
    case 0x02: 
    case 0x03: 
        if (rsd_info->mode == 2)
        {
            p = src + 5;
        }
        else
        {
            p = src + 10;

            if (p[1] == 0xff)
            {
                p = src + 6;
            }
        }

        if (*p != TYPE_date_time_s)
        {
            break;
        }

       
        if ((rsd_info->interval_special) > 0)
        {
            //value = api_dt_buf_to_month(buf + 1);  //转月间隔 待调整
            //value = buf_to_uint32_msb(p + 1); 
        }
        else
        {
            value = buf_to_uint32_msb(p + 1);
        }

        break;

    case 0x01: // 按序号搜索 
        if (*p != TYPE_double_long_unsigned)
        {
            break;
        }

        value = buf_to_uint32_msb(p + 1);
        break;

    default: 
        break;
    }

    return value;
}

// 用于其他模块获取 记录内某一个关联对象的数据内容，
// buf 入参 缓存长度 至少大于20字节。
// buf内读取数据          698格式带tag     01 (成功) + tag + data
// 函数返回 长度   698格式带tag，  返回0时，无数据。
// Record_oad 记录种类，  capture_oad 关联对象， last_no，上n次
// 举例：获取上一条日冻结 正向有功总电能 :Record_oad = 0x50040200, capture_oad = 0x00100200， last_no = 1;
int read_record_data_form_698_protocol(void * instance, uint8_t* buf, uint32_t Record_oad, uint32_t capture_oad, uint8_t last_no, uint16_t bufsize, struct context_698_t *ctx)
{
    nd_dl698_record_req_t req;
    nd_dl698_record_rsp_t rsp;
    uint32_t rcsd[1] = { capture_oad };
    uint16_t capacity = bufsize;
    int ret;

    (void)instance;
    if (capacity > 3)
    {
        capacity -= 3;
    }
    if ((ctx->security_choice == SECURITY_CHOICE_0_Plaintext)
        || (ctx->security_choice == SECURITY_CHOICE_1_Ciphertext))
    {
        if (capacity > Reserved_EsamENCode_Len)
        {
            capacity -= Reserved_EsamENCode_Len;
        }
    }
    memset(&req, 0, sizeof(req));
    req.oad = Record_oad;
    req.selector = 9;
    req.last_no = last_no;
    req.end_mark = 0xffffffffU;
    req.rcsd = rcsd;
    req.rcsd_n = 1;
    req.out = buf;
    req.capacity = capacity;

    ret = ctx->record_port->read(ctx->record_ctx, &req, &rsp);
    if (ret < 0)
    {
        return 0;
    }
    ret = rsp.length;
    if (ret <= 1) //  1 为读不到数据
    {
        ret = 0;
    }
    return ret;
}
