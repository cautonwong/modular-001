#include "targets/stategrid_meter/app/dl698_record_port.h"

#include <stdbool.h>
#include <string.h>

#include "components/core/ports/platform.h"
#include "components/core/ports/record_storage.h"
#include "components/core/ports/resource_access.h"
#include "components/core/types/utils.h"
#include "components/protocol/dl698/fr_698.h"
#include "components/protocol/dl698/fr_698_esam.h"
#include "components/protocol/dl698/fr_axdr.h"
#include "components/protocol/dl698/fr_axdr_codec.h"
#include "targets/stategrid_meter/app/events/gs_record.h"

/* Record selection for GET-Request-Record. The protocol has already consumed
 * the OAD and the selector byte; everything below walks the RSD/RCSD bytes and
 * the stored record exactly as the legacy protocol helpers did, so the
 * response bytes, offsets and DAR codes stay unchanged. */

/* 非周期性冻结判断 */
static uint8_t frz_non_period_type_judge(uint16_t oi)
{

    if ((oi <= 0x5007) && (oi >= 0x5001) && (oi != 0x5005))
    {
        return 0;   //周期性冻结
    }

    return 1;        //非周期性冻结
}

/* 周期性冻结(除去月冻结) 用方法1 时间点筛选时 给予时间点开始再加一个周期的时间范围搜索 */
static int frz_selector_1_add_period(uint32_t oad, struct rsd_info_t* rsd_info)
{
    uint16_t frz_oi = (uint16_t)((oad & 0xFFFF0000) >> 16);

    //判断是否为周期冻结
    if ((1 == frz_non_period_type_judge(frz_oi)) || (frz_oi == 0x5006))
    {
        return -DAR_TYPE_NOT_MATCH;
    }

    rsd_info->end_mark = 0xFFFFFFFF;
    return 1;
}

// 方法1 事件rsd解析
static int decode_rsd_event_selector_1(const uint8_t *in, uint16_t len,
                                       struct rsd_info_t* rsd_info, uint16_t *pos)
{
    uint16_t off = *pos;
    uint16_t rx_offset_cache = 0;
    uint16_t data_len = 0;
    uint32_t rsd_oad = 0;
    uint8_t tag = 0;

    rsd_oad = buf_to_uint32_msb((uint8_t *)&in[off]);
    off = (uint16_t)(off + 4);

    rx_offset_cache = off;
    data_len = axdr_get_len(in + off, (uint16_t)(len - off));
    if (data_len == 0)
    {
        *pos = off;
        return 0;
    }
    rx_offset_cache = (uint16_t)(rx_offset_cache + data_len);
    switch (rsd_oad)
    {
    case 0x201e0200: // 事件发生时间
    case 0x20200200: // 事件结束时间
        tag = in[off++];
        if ((tag != TYPE_date_time_s) || (false == check_698DateTime_valid(&in[off])))
        {
            *pos = rx_offset_cache;
            return 0;
        }
        rsd_info->start_mark = dt_buf_to_second((uint8_t *)&in[off]);
        off = (uint16_t)(off + 7);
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
        tag = in[off++];
        if (tag != TYPE_double_long_unsigned)
        {
            *pos = rx_offset_cache;
            return 0;
        }

        rsd_info->start_mark = buf_to_uint32_msb((uint8_t *)&in[off]);
        off = (uint16_t)(off + 4);
        rsd_info->end_mark = rsd_info->start_mark;
        rsd_info->mode = 1;
        break;

    default:
        off = (uint16_t)(off + data_len);
        *pos = off;
        return 0;
    }

    *pos = off;
    return 1;
}

// 方法2 事件rsd解析
static int decode_rsd_event_selector_2(const uint8_t *in, uint16_t len,
                                       struct rsd_info_t* rsd_info, uint16_t *pos)
{
    uint16_t off = *pos;
    uint16_t value = 0, data_len = 0;
    uint32_t rsd_oad = 0;
    uint16_t rx_offset_cache = 0;
    uint16_t remain = 0, item_len = 0;
    uint8_t tag = 0;

    rsd_oad = buf_to_uint32_msb((uint8_t *)&in[off]);
    off = (uint16_t)(off + 4);

    rx_offset_cache = off;
    remain = (uint16_t)(len - off);
    data_len = axdr_get_len(in + off, remain);
    if (data_len == 0)
    {
        *pos = off;
        return 0;
    }
    remain = (uint16_t)(remain - data_len);
    item_len = axdr_get_len(in + off + data_len, remain);
    if (item_len == 0)
    {
        *pos = off;
        return 0;
    }
    data_len = (uint16_t)(data_len + item_len);
    remain = (uint16_t)(remain - item_len);
    item_len = axdr_get_len(in + off + data_len, remain);
    if (item_len == 0)
    {
        *pos = off;
        return 0;
    }
    data_len = (uint16_t)(data_len + item_len);
    rx_offset_cache = (uint16_t)(rx_offset_cache + data_len);

    switch (rsd_oad)
    {
    case 0x201e0200: // 事件发生时间
    case 0x20200200: // 事件结束时间
        tag = in[off++];
        if ((tag != TYPE_date_time_s) || (false == check_698DateTime_valid(&in[off])))
        {
            *pos = rx_offset_cache;
            return 0;
        }
        rsd_info->start_mark = dt_buf_to_second((uint8_t *)&in[off]);
        off = (uint16_t)(off + 7);

        tag = in[off++];
        if ((tag != TYPE_date_time_s) || (false == check_698DateTime_valid(&in[off])))
        {
            *pos = rx_offset_cache;
            return 0;
        }

        rsd_info->end_mark = dt_buf_to_second((uint8_t *)&in[off]);
        off = (uint16_t)(off + 7);

        // 协议搜索范围前闭后开 ，表内部读取驱动为前闭后闭
        if ((rsd_info->start_mark == 0) && (rsd_info->end_mark == 0))
        {
            rsd_info->start_mark = 1;
        }
        if (rsd_info->end_mark > 0)
        {
            rsd_info->end_mark--;
        }

        if (in[off] != TYPE_null)
        {
            rsd_info->interval = nd_dl698_ti_to_second(in[off + 1],
                buf_to_uint16_msb((uint8_t *)&in[off + 2]));
            off = (uint16_t)(off + 4);
        }
        else
        {
            off = (uint16_t)(off + 1);
        }

        rsd_info->mode = 2;

        if (rsd_oad == 0x20200200)
        {
            rsd_info->mode = 3;
        }

        break;

    case 0x20220200: // 事件记录序号
        tag = in[off++];
        if (tag != TYPE_double_long_unsigned)
        {
            *pos = rx_offset_cache;
            return 0;
        }

        rsd_info->start_mark = buf_to_uint32_msb((uint8_t *)&in[off]);
        off = (uint16_t)(off + 4);

        tag = in[off++];
        if (tag != TYPE_double_long_unsigned)
        {
            *pos = rx_offset_cache;
            return 0;
        }

        rsd_info->end_mark = buf_to_uint32_msb((uint8_t *)&in[off]);
        off = (uint16_t)(off + 4);

        if ((rsd_info->start_mark == 0) && (rsd_info->end_mark == 0))
        {
            rsd_info->start_mark = 1;
        }
        if (rsd_info->end_mark > 0)
        {
            rsd_info->end_mark--;
        }

        tag = in[off++];
        if (tag != TYPE_null)
        {
            if (tag != TYPE_double_long_unsigned)
            {
                *pos = rx_offset_cache;
                return 0;
            }

            rsd_info->interval = buf_to_uint32_msb((uint8_t *)&in[off]);
            off = (uint16_t)(off + 4);
        }

        rsd_info->mode = 1;

        break;


    default:
        off = (uint16_t)(off + data_len);
        *pos = off;
        return 0;
    }

    *pos = off;
    return 1;
}

// 方法1 冻结rsd解析
static int decode_rsd_freeze_selector_1(uint32_t oad, const uint8_t *in,
                                        uint16_t len, struct rsd_info_t* rsd_info,
                                        uint16_t *pos)
{
    uint16_t off = *pos;
    uint16_t data_len = 0;
    uint16_t rx_offset_cache = 0;
    uint32_t rsd_oad = 0;
    uint8_t tag = 0;

    rsd_oad = buf_to_uint32_msb((uint8_t *)&in[off]);
    off = (uint16_t)(off + 4);

    rx_offset_cache = off;
    data_len = axdr_get_len(in + off, (uint16_t)(len - off));
    if (data_len == 0)
    {
        *pos = off;
        return 0;
    }
    rx_offset_cache = (uint16_t)(rx_offset_cache + data_len);

    switch (rsd_oad)
    {
    case 0x20210200: // 冻结时间
        tag = in[off++];
        if ((tag != TYPE_date_time_s) || (false == check_698DateTime_valid(&in[off])))
        {
            *pos = rx_offset_cache;
            return 0;
        }

        rsd_info->start_mark = dt_buf_to_second((uint8_t *)&in[off]);
        off = (uint16_t)(off + 7);
        rsd_info->end_mark = rsd_info->start_mark;
        rsd_info->mode = 2;
        frz_selector_1_add_period(oad, rsd_info);
        break;

    case 0x20230200: // 冻结记录序号
        tag = in[off++];
        if (tag != TYPE_double_long_unsigned)
        {
            *pos = rx_offset_cache;
            return 0;
        }
        rsd_info->start_mark = buf_to_uint32_msb((uint8_t *)&in[off]);
        off = (uint16_t)(off + 4);
        rsd_info->end_mark = rsd_info->start_mark;
        rsd_info->mode = 1;
        break;

    default:
        off = (uint16_t)(off + data_len);
        *pos = off;
        return 0;
    }

    *pos = off;
    return 1;
}

// 方法2 冻结rsd解析
static int decode_rsd_freeze_selector_2(uint32_t oad, const uint8_t *in,
                                        uint16_t len, struct rsd_info_t* rsd_info,
                                        uint16_t *pos)
{
    uint16_t off = *pos;
    uint16_t value = 0;
    uint32_t rsd_oad = 0;
    uint16_t oi = get_OAD_OI(oad);
    uint16_t data_len = 0;
    uint16_t rx_offset_cache = 0;
    uint16_t remain = 0, item_len = 0;
    uint8_t tag = 0;

    rsd_oad = buf_to_uint32_msb((uint8_t *)&in[off]);
    off = (uint16_t)(off + 4);

    rx_offset_cache = off;
    remain = (uint16_t)(len - off);
    data_len = axdr_get_len(in + off, remain);
    if (data_len == 0)
    {
        *pos = off;
        return 0;
    }
    remain = (uint16_t)(remain - data_len);
    item_len = axdr_get_len(in + off + data_len, remain);
    if (item_len == 0)
    {
        *pos = off;
        return 0;
    }
    data_len = (uint16_t)(data_len + item_len);
    remain = (uint16_t)(remain - item_len);
    item_len = axdr_get_len(in + off + data_len, remain);
    if (item_len == 0)
    {
        *pos = off;
        return 0;
    }
    data_len = (uint16_t)(data_len + item_len);
    rx_offset_cache = (uint16_t)(rx_offset_cache + data_len);

    switch (rsd_oad)
    {
    case 0x20210200: // 冻结时间
        tag = in[off++];
        if ((tag != TYPE_date_time_s) || (false == check_698DateTime_valid(&in[off])))
        {
            *pos = rx_offset_cache;
            return 0;
        }
        rsd_info->start_mark = dt_buf_to_second((uint8_t *)&in[off]);
        off = (uint16_t)(off + 7);

        tag = in[off++];
        if ((tag != TYPE_date_time_s) || (false == check_698DateTime_valid(&in[off])))
        {
            *pos = rx_offset_cache;
            return 0;
        }

        rsd_info->end_mark = dt_buf_to_second((uint8_t *)&in[off]);
        off = (uint16_t)(off + 7);

        // 协议搜索范围前闭后开 ，表内部读取驱动为前闭后闭
        if ((rsd_info->start_mark == 0) && (rsd_info->end_mark == 0))
        {
            rsd_info->start_mark = 1;
        }
        if (rsd_info->end_mark > 0)
        {
            rsd_info->end_mark--;
        }

        if (in[off] != TYPE_null)
        {
            //周期性冻结  间隔必须与冻结周期单位一致,否则返回 DAR=3
            if ((oi <= 0x5007) && (oi >= 0x5001) && (oi != 0x5005))
            {
                //只支持秒，分，时，日, 月 间隔
                if ((in[off] != TYPE_TI) || (in[off + 1] > 5))
                {
                    *pos = rx_offset_cache;
                    return 0;
                }

                //只有冻结支持冻结间隔搜索
                if ((oi < 0x5000) || (oi > 0x5011))
                {
                    *pos = rx_offset_cache;
                    return 0;
                }

                value = buf_to_uint16_msb((uint8_t *)&in[off + 2]);

                if (!(((in[off + 1] == 1) && (oi == 0x5002)) || ((in[off + 1] == 2) && (oi == 0x5003))
                    || ((in[off + 1] == 3) && (oi == 0x5004)) || ((in[off + 1] == 4) && (oi == 0x5006))
                    || ((in[off + 1] == 0) && (oi == 0x5001)) || ((in[off + 1] == 5) && (oi == 0x5007))))
                {
                    *pos = rx_offset_cache;
                    return 0;
                }

                rsd_info->interval = nd_dl698_ti_to_second(in[off + 1], value);
                rsd_info->interval_special = 0;
                if ((in[off + 1] == 4) && (oi == 0x5006) && (value != 0))    //月冻结月间隔特殊处理
                {
                    rsd_info->interval_special = value;
                }
            }
            else
            {
                rsd_info->interval = 0;
                rsd_info->interval_special = 0;
            }

            off = (uint16_t)(off + 3);
        }

        off = (uint16_t)(off + 1);

        rsd_info->mode = 2;
        break;

    case 0x20230200: // 冻结记录序号     selector_2_seq()
        tag = in[off++];
        if (tag != TYPE_double_long_unsigned)
        {
            *pos = rx_offset_cache;
            return 0;
        }

        rsd_info->start_mark = buf_to_uint32_msb((uint8_t *)&in[off]);
        off = (uint16_t)(off + 4);

        tag = in[off++];
        if (tag != TYPE_double_long_unsigned)
        {
            *pos = rx_offset_cache;
            return 0;
        }

        rsd_info->end_mark = buf_to_uint32_msb((uint8_t *)&in[off]);
        off = (uint16_t)(off + 4);

        if ((rsd_info->start_mark == 0) && (rsd_info->end_mark == 0))
        {
            rsd_info->start_mark = 1;
        }
        if (rsd_info->end_mark > 0)
        {
            rsd_info->end_mark--;
        }

        tag = in[off++];
        if (tag != TYPE_null)
        {
            if (tag != TYPE_double_long_unsigned)
            {
                *pos = rx_offset_cache;
                return 0;
            }
            rsd_info->interval = buf_to_uint32_msb((uint8_t *)&in[off]);
            off = (uint16_t)(off + 4);
        }

        rsd_info->mode = 1;

        break;

    default:
        off = (uint16_t)(off + data_len);
        *pos = off;
        return 0;
    }

    *pos = off;
    return 1;
}

// 方法9 上n次rsd解析
static int decode_rsd_selector_9(const uint8_t *in, uint16_t *pos,
                                 struct rsd_info_t* rsd_info)
{
    uint16_t off = *pos;

    rsd_info->last_no = in[off++];

    rsd_info->start_mark = 0;
    rsd_info->end_mark = 0xffffffffU;
    rsd_info->mode = 0;

    *pos = off;
    return 1;
}

//rsd 解析
static int record_decode_rsd(uint32_t oad, uint8_t selector,
                             const uint8_t *in, uint16_t len,
                             struct rsd_info_t* rsd_info, uint16_t *pos)
{
    uint8_t oad_type = (uint8_t)(oad >> 28);
    int ret = -DAR_RW_REJECT; //0;

    memset((uint8_t *)rsd_info, 0, sizeof(struct rsd_info_t));
    rsd_info->select = selector;
    *pos = 0;

    switch (selector)
    {

    case 0: // NULL
        return 0;

    case 1:
        // 周期性冻结方法1 需至少多搜索一个周期  // 待添加
        if (oad_type == 5)// 冻结
        {
            ret = decode_rsd_freeze_selector_1(oad, in, len, rsd_info, pos);
        }
        else // 事件
        {
            ret = decode_rsd_event_selector_1(in, len, rsd_info, pos);
        }
        break;

    case 2:
        if (oad_type == 5)
        {
            ret = decode_rsd_freeze_selector_2(oad, in, len, rsd_info, pos);
        }
        else
        {
            ret = decode_rsd_event_selector_2(in, len, rsd_info, pos);
        }
        break;

    case 9:
        ret = decode_rsd_selector_9(in, pos, rsd_info);
        break;

    default:
        break;
    }

    return ret;
}

//检查搜索的关联对象是否存在
uint8_t check_capture_exist(uint32_t rcsd_req, uint32_t rcsd_src)
{
    volatile   uint8_t type = 0, attr_req = 0, attr_src = 0, index_req = 0,index_src = 0, schem_req = 0, schem_src = 0, index_limit = 0;
    uint16_t oi_req = 0, oi_src = 0;

    //常规
    if (rcsd_req == rcsd_src)
    {
        return true;
    }

    //特殊
    type = get_OAD_Class(rcsd_req);
    attr_req = get_OAD_Attribute(rcsd_req);
    index_req = get_OAD_Index(rcsd_req);
    oi_req = get_OAD_OI(rcsd_req);
    schem_req = get_OAD_Schem(rcsd_req);

    attr_src = get_OAD_Attribute(rcsd_src);
    index_src = get_OAD_Index(rcsd_src);
    oi_src = get_OAD_OI(rcsd_src);
    schem_src = get_OAD_Schem(rcsd_src);

    if ((type) == 0) //电能
    {
        if( index_req > 13 )  return false; // 不存在的费率  // 或者改为 fee num
        if((oi_req == oi_src) && (schem_req == schem_src))
        {
            if (((attr_req == 2) || (attr_req == 4)) && ((attr_src == 2) || (attr_src == 4)))
            {
                if((index_req == index_src) || (index_src == 0))
                {
                    return true;
                }
            }
        }
    }
    else if ((type) == 2) //变量
    {
        switch(oi_req)
        {
            case 0x2000://电压
            case 0x2001://电流
            case 0x2002://电压相角
            case 0x2003://电压电流相角
            case 0x2004://有功功率
            case 0x2005://无功功率
            case 0x2006://视在功率
            case 0x200A://功率因素
                if((oi_req == oi_src) && (schem_req == schem_src))
                {
                    if (((attr_req == 2)) && ((attr_src == 2)))
                    {
                        if((oi_req >= 0x2000) && (oi_req <= 0x2003))
                        {
                            index_limit = 1;
                        }
                        else
                        {
                            index_limit = 2;
                        }

                        if( index_req > index_limit ) // 不存在
                        {
                            return false;
                        }

                        if((index_req == index_src) || (index_src == 0))
                        {
                            return true;
                        }
                    }
                }

            break;
            default:
                break;
        }

    }

    return false;
}

//协议列选打包    rcsd_req:列选oad，   rcsd_src：原关联对象oad，
//mode：0，不拷贝数据，只计算长度   1，  解析数据，并返回长度
static int _record_data_package_01(void * instance,  uint8_t *des, uint8_t *src, uint32_t *rcsd_req, uint32_t *rcsd_src, uint8_t mode, void *ctx)
{
    struct context_698_t *p_ctx = (struct context_698_t *)ctx;
    uint32_t i, k, n;
    uint8_t *p_des = des, *p_src = src;
int single_len, orig_len;
    uint8_t tmpbuf[200];//单个oad最大长度

    for(i=1; i < (rcsd_req[0] + 1); i++)
    {
        p_src = src;
        for(k=1; k < (rcsd_src[0] + 1); k++)
        {
            if (true == check_capture_exist(rcsd_req[i], rcsd_src[k]))
            {
                single_len = nd_record_storage_change_format(p_ctx->record_storage, tmpbuf, p_src, rcsd_req[i], 0, ND_RECORD_GET_STORE_LEN);
                if (single_len < 0)
                {
                    single_len = p_ctx->object_size(instance, tmpbuf, rcsd_req[i]);
                }

                if (single_len > 0)
                {
                    // 个别数据仍需特殊处理
                    for (n = 0; n < (uint32_t)single_len; n++) // 数据全f时 转空
                    {
                        if (p_src[n] != 0xff)
                        {
                            break;
                        }
                    }
                    if (n >= (uint32_t)single_len)
                    {
                        if (mode)
                        {
                            *p_des = TYPE_null;
                        }
                        p_des++;
                        p_src += single_len;
                    }
                    else
                    {
                        orig_len = nd_record_storage_change_format(p_ctx->record_storage, tmpbuf, p_src, rcsd_req[i], rcsd_src[k], ND_RECORD_READ);
                        if (orig_len >= 0)
                        {
                            if (mode)
                                memcpy(p_des, tmpbuf, orig_len);
                        }
                        else
                        {
                            orig_len = single_len;
                            if (mode)
                                memcpy(p_des, p_src, single_len);
                        }

                        p_des += orig_len;
                        p_src += single_len;
                    }

                }
                else
                {
                    if (mode)
                    {
                        *p_des = TYPE_null;
                    }
                    p_des++;
                    p_src++;
                }
                break;
            }
            else
            {
                single_len = nd_record_storage_change_format(p_ctx->record_storage, tmpbuf, p_src, rcsd_src[k], 0, ND_RECORD_GET_STORE_LEN);
                if (single_len < 0)
                {
                    single_len = p_ctx->object_size(instance, tmpbuf, rcsd_src[k]);
                }

                if (single_len > 0)
                {
                    p_src += single_len;
                }
                else
                {
                    p_src++;
                }
            }
        }

        if (k >= (rcsd_src[0]+1))
        {
            if (mode)
            {
                *p_des = TYPE_null;
            }
            p_des++;
        }
    }

    return (p_des - des);
}

//获取协议列选打包长度   rcsd_req:列选oad，   rcsd_src：原关联对象oad，   mode：0，不拷贝数据，只计算长度。  1，  解析数据，并返回长度
static int get_package_01_len(void * instance,  uint8_t *des, uint8_t *src, uint32_t *rcsd_req, uint32_t *rcsd_src, void *ctx)
{
    return _record_data_package_01(instance,  des, src, rcsd_req, rcsd_src, 0, ctx);
}

//协议列选打包   rcsd_req:列选oad，   rcsd_src：原关联对象oad，   mode：0，不拷贝数据，只计算长度。  1，  解析数据，并返回长度
static int record_package_01(void * instance,  uint8_t *des, uint8_t *src, uint32_t *rcsd_req, uint32_t *rcsd_src, void *ctx)
{
    return _record_data_package_01(instance,  des, src, rcsd_req, rcsd_src, 1, ctx);
}

static int record_response_null(uint8_t *resbuf)
{
    resbuf[0] = 0;
    return 1;
}

//rcsd请求的方案号处理，返回方案号
static uint8_t rcsd_req_schem_pro(uint32_t oad, uint32_t *rcsd_req)
{
    uint8_t i, schemNo = 0;
    //方案号
    if((oad&0xFFFF0000) == 0x50020000)
    {
        for(i = 1; i <= *(rcsd_req); i++ )
        {
            if((0x2021 != get_OAD_OI(*(rcsd_req + i)))  && (0x2023 != get_OAD_OI(*(rcsd_req + i))))
            {
                break;
            }
        }

        if (i > *(rcsd_req))
        {
            i = 1;      //找不到取第一个
        }

        schemNo = get_OAD_Schem((*(rcsd_req + i)));

        if (schemNo > 7)
        {
            schemNo = 0;
        }

        //修改 请求的方案号
        for(i = 1; i <= *(rcsd_req); i++ )
        {
            if((0x2021 == get_OAD_OI(*(rcsd_req + i))) || (0x2023 == get_OAD_OI(*(rcsd_req + i))))
            {
                *(rcsd_req + i) |=  (schemNo<<13);  // 分钟冻结 记录头 先加方案号
            }
        }
    }
    else // 其他
    {
        schemNo = 0;
    }
    return schemNo;
}


//协议筛选该条记录是否符合检索时间区间或时间点，主要用于非周期性的时间检索
//入参src:记录内容            non_period
//0: 不满足检索范围的
//1: 方法1按时间检索条件满足
//2: 方法2按时间检索条件满足,或无需协议层筛选的都返回2;
uint8_t select_record_time_check(uint8_t *src, uint8_t non_period, struct rsd_info_t *rsd_info){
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


//读记录型数据打包
static int record_data_package(void * instance, uint32_t oad, uint8_t* buf, struct rsd_info_t *rsd_info, uint32_t *rcsd_info, uint16_t buf_size,  void *ctx)
{
    const nd_resource_port_t *port = ((struct context_698_t *)ctx)->resource;

#ifndef WIN32
    struct context_698_t* p_ctx = (struct context_698_t*)ctx;
    const nd_platform_port_t *platform = ((struct context_698_t *)ctx)->platform;
    uint32_t record_save_index = 0;
    struct circular_info_t circular_info = {0};
    uint32_t *rcsd_req = (uint32_t *)rcsd_info; // 待定
    uint8_t *ptr_tmp = ((struct context_698_t *)ctx)->apdu_cache;
    uint32_t rcsd_src[REQ_RCSD_MAXNUM];//设置的关联对象，用于与请求的关联对象作比对筛选
    uint16_t i, read_num, number = 0;
    uint16_t judge_size, one_len = 0,len = 0;
    uint8_t count = 0, rcsd_schem = 0, non_period = 0, check_result = 0;
    uint32_t oad_schem = 0, value = 0;
    uint8_t *p = (buf + 3); // 预留3个字节条数
    uint8_t attr = get_OAD_Attribute(oad);
    uint16_t oi = get_OAD_OI(oad);
    int ret = 0;
    uint8_t channel = 0;

    //协议安全传输
    if((p_ctx))
    {
		if (buf_size > 3) //预留 长度数据
        {
            buf_size -= 3;
        }
        if (((SECURITY_CHOICE_1_Ciphertext == p_ctx->security_choice) ||(SECURITY_CHOICE_0_Plaintext  == p_ctx->security_choice)))
        {
            if (buf_size > Reserved_EsamENCode_Len) //预留 加密数据
            {
                buf_size -= Reserved_EsamENCode_Len;
            }
        }
    }

    if((p_ctx)&&(p_ctx->channel < FR_698_CHL_NUM))
    {
        channel = p_ctx->channel;
    }

      //检查 读取的记录型oad合法性
    ret = check_record_table_oad__support(instance, oad);
    if (ret < 0)
    {
        return -DAR_OBJECT_NOT_EXIST;
    }

    if((0x3005 == oi ) && (attr != 7))
    {
        return record_response_null(buf);
    }

    rcsd_schem = rcsd_req_schem_pro(oad, rcsd_req);
    oad_schem = oad | (rcsd_schem<<13);
    ret = nd_record_storage_save_index(((struct context_698_t *)ctx)->record_storage, oad_schem, &record_save_index);
    if(ret < 0)
    {
        return -DAR_OBJECT_NOT_EXIST;
    }

    non_period = frz_non_period_type_judge((uint16_t)(oad>>16));

    //---获取条数

    circular_info.start_mark = rsd_info->start_mark;
    circular_info.end_mark = rsd_info->end_mark;
    circular_info.mode =   rsd_info->mode;

    //--------读取事件时 确认上报         - 读取失败也确认
    if (p_ctx) // 协议进来
    {
        if ((oad & 0xF0000000) == 0x30000000)
        {
            report_3320list_confirmed(instance, channel, oad, 0, ctx);
        }
    }
    //--------

    switch(rsd_info->select)
    {
        case 0:
            //ret = GET_record_sel_0(instance, pipeline, mesg);
            //circular_info.curr_num--;
            break;

        case 1:
        case 2:
            if((1 == non_period) && ((rsd_info->mode == 2) || (rsd_info->mode == 3))) //方法1/2 非周期性类 按时间搜索时 由协议筛选
            {
                rsd_info->interval = 0;
                circular_info.mode = 0;
            }
            ret = nd_log_output_port(port, record_save_index,  ptr_tmp, 1, &circular_info);
            circular_info.mode =   rsd_info->mode;

            if ((0 == non_period) && (rsd_info->select == 1) && ((rsd_info->mode == 2) || (rsd_info->mode == 3))) //方法1  周期性冻结 按时间搜索 返回最近一条
            {
                if(circular_info.valid_num > 1)
                {
                    circular_info.valid_num = 1;
                }
            }
            break;

        case 9: //上n次
            ret = nd_log_output_port(port, record_save_index,  ptr_tmp, 1, &circular_info);

            if (rsd_info->last_no == 0) // WS测试要求 读取上0次返回越界
            {
                return -DAR_BUFFER_OVERFLOW;
            }

            if (/*(rsd_info->last_no == 0) || */(rsd_info->last_no > circular_info.valid_num))
            {
                return record_response_null(buf);
            }
            circular_info.curr_num = circular_info.valid_num - rsd_info->last_no;
            circular_info.valid_num = circular_info.curr_num + 1;
            break;
        default:
            break;
    }

    if (circular_info.unit_size > (cache_max)) // 单条记录长度 大于2000. 返回空处理
    {
        return record_response_null(buf);
    }

    if (circular_info.valid_num == 0)
    {
        return record_response_null(buf);
    }
    //------------

    //获取关联对象
    get_capture_list(instance, oad_schem, rcsd_src, 3);

    check_result = 0;
    read_num = circular_info.valid_num;
    for (i = circular_info.curr_num; i < read_num; i++)
    {
        nd_platform_watchdog_kick(platform);
        //获取1条记录内容
        ret = nd_log_output_port(port, record_save_index,  ptr_tmp, circular_info.unit_size, &circular_info);
        if(ret < 0)
        {
            return -DAR_OTHERS_ERROR;
        }


        //-----长度判断
        if (one_len == 0)
        {
            //预算打包长度
            one_len = get_package_01_len(instance, p+len, ptr_tmp, rcsd_req, rcsd_src, ctx);
        }

        if (check_result == 1) //非周期性 方法1 按时间检索 若有多条，返回记录序号最大的一条
        {
            judge_size = p - buf + one_len;
        }
        else
        {
            judge_size = (p - buf + len + one_len);
        }


        if((judge_size) > (buf_size)) //待调整 // 预留esam 加密 字节数
        {
            //return -DAR_BUFFER_OVERFLOW;
            break;
            //if(p_ctx)
            //{
            //    p_ctx->next_index = 1;
            //}
            //return len;//-DAR_BUFFER_OVERFLOW;
        }
        //-----------

        //----协议筛选
        if (rsd_info->interval_special)
        {
            rsd_info->interval = rsd_info->interval_special;
        }
        if (rsd_info->interval > 0)
        {
            value = get_interval_basic_value(ptr_tmp, rsd_info);

            if (number == 0)
            {
                circular_info.start_mark = value;
            }

            if (value == circular_info.start_mark)
            {
                one_len = record_package_01(instance, p+len, ptr_tmp, rcsd_req, rcsd_src, ctx);
                len += one_len;
                number++;
                circular_info.start_mark += rsd_info->interval;
            }
            else if (value > circular_info.start_mark)
            {
                if (((value - circular_info.start_mark) % rsd_info->interval) == 0)
                {
                    one_len = record_package_01(instance, p+len, ptr_tmp, rcsd_req, rcsd_src, ctx);
                    len += one_len;
                    number++;
                    circular_info.start_mark = value + rsd_info->interval;
                }
                else
                {
                    // 方法2读取 周期性冻结 返回应为 以搜索范围内第一条时间点作为起始时间 + 整数倍间隔时间
                    circular_info.start_mark += (((value - circular_info.start_mark) / rsd_info->interval) + 1) * rsd_info->interval;

                    // 方法2读取 周期性冻结 返回应为 读取起始时间 + 整数倍间隔时间
                    //circular_info.start_mark = circular_info.start_mark + rsd_info->interval;
                }
            }
        }
        else
        {
            //协议判断是否符合要求
            check_result = select_record_time_check(ptr_tmp, non_period, rsd_info);
            if ( check_result > 0 )
            {
                if ((check_result == 1) && (number >= 1)) // 至少已搜索到一条  方法1
                {
                    len -= one_len; //
                    number = 0;
                }

                //开始打包
                one_len = record_package_01(instance, p+len, ptr_tmp, rcsd_req, rcsd_src, ctx);
                len += one_len;
                number++;
            }
        }

    }

    count = axdr_len_encode(buf, number);

    if (count < 3)
    {
        ndv_memcopy(buf + count, p, len);
    }
    len += count;

    return (int)len;
#endif
}

//rcsd 解析并回显；返回 1 成功，负数为 DAR 错误
static int record_decode_rcsd(void * instance, const nd_dl698_record_req_t *req,
                              uint32_t *rcsd_list, uint16_t *pos,
                              uint8_t *out, uint16_t *wr)
{
    const uint8_t *in = req->input;
    uint16_t off = *pos;
    uint8_t i, schemNo = 0xFF;

    //RCSD 个数
    rcsd_list[0] = in[off++];

    if (rcsd_list[0] > REQ_RCSD_MAXNUM) // 请求的rcsd个数超出，返回错误
    {
        out[(*wr)++] = 0x00; //rcsd 补0
        *pos = off;
        return -DAR_RW_REJECT;
    }
    else // 赋值rcsd
    {
        if (rcsd_list[0] == 0) //全选
        {
            if(0x50020200 == req->oad)
            {
                out[(*wr)++] = 0x00; //rcsd 补0
                *pos = off;
                return -DAR_RW_REJECT;
            }
            get_capture_list(instance, req->oad, rcsd_list, 3);

            out[(*wr)++] = (uint8_t)rcsd_list[0];
            for (i = 0; i < rcsd_list[0]; i++)
            {
                out[(*wr)++] = 0; // rcsd:oad
                uint32_to_buf_msb(rcsd_list[1 + i], &out[*wr]);
                *wr = (uint16_t)(*wr + 4);
            }
        }
        else
        {
            out[(*wr)++] = (uint8_t)rcsd_list[0];

            schemNo = 0xFF;

            for (i = 0; i < rcsd_list[0]; i++)
            {
                out[(*wr)++] = in[off++]; // csd
                memcpy(&out[*wr], &in[off], 4);
                rcsd_list[1 + i] = buf_to_uint32_msb((uint8_t *)&in[off]);
                off = (uint16_t)(off + 4);
                *wr = (uint16_t)(*wr + 4);

                if ((req->oad&0xFFFF0000) == 0x50020000)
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
                *pos = off;
                return -DAR_RW_REJECT;
            }
        }
    }

    *pos = off;
    return 1;
}

/* Package-only read for the 3011 report: input is the selector-9 payload
 * followed by the RCSD, and out receives just the record package. */
static int record_port_package_only(void * instance,
                                    struct context_698_t *link,
                                    const nd_dl698_record_req_t *req,
                                    nd_dl698_record_rsp_t *rsp)
{
    struct rsd_info_t rsd_info;
    uint32_t rcsd_list[REQ_RCSD_MAXNUM + 1];
    uint16_t pos = 0;
    uint8_t i;
    int ret;

    memset(&rsd_info, 0, sizeof(rsd_info));
    rsd_info.select = 9;
    rsd_info.last_no = req->input[pos++];
    rsd_info.start_mark = 0;
    rsd_info.end_mark = 0xffffffffU;
    rsd_info.mode = 0;

    rcsd_list[0] = req->input[pos++];
    if (rcsd_list[0] > REQ_RCSD_MAXNUM)
    {
        rsp->dar = DAR_RW_REJECT;
        return -1;
    }
    if (rcsd_list[0] == 0)
    {
        get_capture_list(instance, req->oad, rcsd_list, 3);
    }
    else
    {
        for (i = 0; i < rcsd_list[0]; i++)
        {
            pos++; /* csd */
            rcsd_list[1 + i] = buf_to_uint32_msb((uint8_t *)&req->input[pos]);
            pos = (uint16_t)(pos + 4);
        }
    }

    ret = record_data_package(instance, req->oad, req->out, &rsd_info,
                              rcsd_list, req->capacity, link);
    rsp->consumed = pos;
    if (ret < 0)
    {
        rsp->dar = (int16_t)-ret;
        return -1;
    }
    rsp->length = (uint16_t)ret;
    return 0;
}

static int record_port_read(void * ctx, const nd_dl698_record_req_t *req,
                            nd_dl698_record_rsp_t *rsp)
{
    struct context_698_t *link = (struct context_698_t *)ctx;
    void *instance = link->object_ctx;
    struct rsd_info_t rsd_info;
    uint32_t rcsd_list[REQ_RCSD_MAXNUM + 1];
    uint8_t *out = req->out;
    uint16_t pos = 0;
    uint16_t wr = 0;
    uint16_t sel_off = 0;
    int rsd_ret;
    int rcsd_ret;
    int ret;

    rsp->length = 0;
    rsp->consumed = 0;
    rsp->dar = 0;

    if (req->selector == ND_DL698_RECORD_SELECT_PACKAGE)
    {
        return record_port_package_only(instance, link, req, rsp);
    }

    //RSD
    rsd_ret = record_decode_rsd(req->oad, req->selector, req->input,
                                req->input_len, &rsd_info, &pos);
    if (rsd_ret < 0)
    {
        pos = (uint16_t)(pos + axdr_get_len(req->input + pos,
                                            (uint16_t)(req->input_len - pos)));
        out[0] = 0x00; //rcsd
        out[1] = 0x00;//DAR
        out[2] = (uint8_t)-rsd_ret;
        rsp->length = 3;
        rsp->consumed = pos;
        rsp->dar = (int16_t)-rsd_ret;
        return -1;
    }

    //RCSD
    rcsd_ret = record_decode_rcsd(instance, req, rcsd_list, &pos, out, &wr);

    if(rsd_ret == 0)
    {
        out[wr++] = 0x00;//DAR
        out[wr++] = DAR_TYPE_NOT_MATCH;
        rsp->length = wr;
        rsp->consumed = pos;
        rsp->dar = DAR_TYPE_NOT_MATCH;
        return -1;
    }

    if ((rcsd_ret < 0 ))
    {
        pos = (uint16_t)(pos + axdr_get_len(req->input + pos,
                                            (uint16_t)(req->input_len - pos)));
        out[wr++] = 0x00;//DAR
        out[wr++] = (uint8_t)-rcsd_ret;
        rsp->length = wr;
        rsp->consumed = pos;
        rsp->dar = (int16_t)-rcsd_ret;
        return -1;
    }

    //安全模式判断
    ret = security_mode_word_check(link->object_ctx, req->pipeline, 0, req->oad);
    if(ret < 0)
    {
        pos = (uint16_t)(pos + axdr_get_len(req->input + pos,
                                            (uint16_t)(req->input_len - pos)));
        out[wr++] = 0x00;//DAR
        out[wr++] = (uint8_t)-ret;
        rsp->length = wr;
        rsp->consumed = pos;
        rsp->dar = (int16_t)-ret;
        return -1;
    }

    sel_off = wr++;
    ret = record_data_package(instance, req->oad, out + wr, &rsd_info,
                              rcsd_list, (uint16_t)(req->capacity - wr), link);
    if (ret < 0)
    {
        out[sel_off] = 0;
        out[sel_off + 1] = (uint8_t)-ret; // 无记录
        rsp->length = (uint16_t)(sel_off + 2);
        rsp->consumed = pos;
        rsp->dar = (int16_t)-ret;
        return -1;
    }

    out[sel_off] = 1;// 有记录
    rsp->length = (uint16_t)(sel_off + 1 + ret);
    rsp->consumed = pos;
    return 0;
}

// 用于其他模块获取 记录内某一个关联对象的数据内容，
// buf 入参 缓存长度 至少大于20字节。
// buf内读取数据          698格式带tag     01 (成功) + tag + data
// 函数返回 长度   698格式带tag，  返回0时，无数据。
// Record_oad 记录种类，  capture_oad 关联对象， last_no，上n次
// 举例：获取上一条日冻结 正向有功总电能 :Record_oad = 0x50040200, capture_oad = 0x00100200， last_no = 1;
int read_record_data_form_698_protocol(void * instance, uint8_t* buf, uint32_t Record_oad, uint32_t capture_oad, uint8_t last_no, uint16_t bufsize, struct context_698_t *ctx)
{
    int ret = 0;
    struct rsd_info_t rsd_info;
    uint32_t rcsd_info[2] = {0};

    memset(&rsd_info, 0,sizeof(rsd_info));

    rsd_info.select = 9;
    rsd_info.last_no = last_no;
    rsd_info.start_mark = 0;
    rsd_info.end_mark = 0xffffffffU;
    rsd_info.mode = 0;

    rcsd_info[0] = 1;
    rcsd_info[1] = capture_oad;

    ret = record_data_package(instance, Record_oad, buf, &rsd_info, &rcsd_info[0], bufsize,  ctx);

    if ((ret <= 1)) //  1 为读不到数据
    {
        ret = 0;
    }

    return ret;
}

static const nd_dl698_record_port_t record_port = {
    .read = record_port_read,
};

const nd_dl698_record_port_t *dl698_record_port(void)
{
    return &record_port;
}
