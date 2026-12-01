#include "components/core/types/utils.h"
#include "components/core/ports/pipeline_view.h"
#include "components/core/fifo/fifo.h"
#include "fr_698.h"
#include "fr_698_internal.h"
#include "fr_698_esam.h"
#include <string.h>

#define GetRequestNormal            1
#define GetRequestNormalList        2
#define GetRequestRecord            3
#define GetRequestRecordList        4
#define GetRequestNext              5
#define GetRequestMD5               6
#define GetRequestSimplifyRecord    23


int get_GET_Request_len(void *, void * pipeline, nd_dl698_msg_t*)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint16_t tmp_num = 1, rsd_len = 0, rcsd_len = 0;
    int i = 0;
    uint8_t list = 0;

    uint8_t *apdu = ctx->apdu_d_rx + ctx->apdu_rx_offset;
    uint8_t  *p;

    p = apdu;
    if (ctx->choice > GetRequestNext){
        return -1;
    }
    if (ctx->choice == GetRequestNext){
        p += 2;
    }else{
        list = 1;
        if ((ctx->choice == 0x02) || (ctx->choice == 0x04)){

            p += axdr_decode(TYPE_octet_string, p, &tmp_num);
            list = tmp_num;
            //list = apdu[0];
            //len++;
        }

        for (i = 0; i < list; i++){
            if ((uint16_t)(p - apdu) + 4 > fr_698_rx_remaining(ctx)){
                return -1;
            }
            p += 4;
            if ((ctx->choice == 0x03) || (ctx->choice == 0x04)){
                rsd_len = 0;
                rcsd_len = 0;
                p += axdr_record_len_get(p,
                        (uint16_t)(fr_698_rx_remaining(ctx) - (uint16_t)(p - apdu)),
                        &rsd_len, &rcsd_len);
                if (rsd_len == 0 || rcsd_len == 0){
                    return -1;
                }
            }
        }
    }
    return (p - apdu);
}


static nd_dl698_object_fn fr_get_port_method(const nd_dl698_object_port_t *port,
                                             uint8_t oia1)
{
    switch (oia1) {
    case 0x0:
        return port->energy;
    case 0x1:
        return port->demand;
    case 0x2:
    case 0x4:
        return port->parameter;
    case 0x3:
        return port->event;
    case 0x5:
        return port->freeze;
    case 0x8:
        return port->control;
    case 0x7:
    case 0xF:
        return port->other;
    case 0x6:
    case 0xE:
        return port->monitor;
    default:
        return NULL;
    }
}

/* Runs one GET through the product port. The caller supplies the output
 * buffer and capacity; no_context mirrors the legacy internal read with no
 * live 698 session. */
int fr_698_object_get(void * instance, struct context_698_t *ctx,
                      uint32_t oad, uint8_t *out, uint16_t capacity,
                      uint8_t no_context)
{
    const nd_dl698_object_port_t *port = ctx->object_port;
    nd_dl698_object_fn method = NULL;
    nd_dl698_object_req_t req;
    nd_dl698_object_rsp_t rsp;
    int r;

    (void)instance;
    if (port != NULL) {
        method = fr_get_port_method(port, get_OAD_OIA1(oad));
    }
    if (method == NULL) {
        return -DAR_OBJECT_NOT_EXIST;
    }

    memset(&req, 0, sizeof(req));
    req.oad = oad;
    req.oid = get_OAD_OI(oad);
    req.access = ND_DL698_ACCESS_GET;
    req.ca = 0xFF;
    req.no_context = no_context;
    if (!no_context) {
        req.channel = ctx->channel;
        req.sa = ctx->SA;
        req.ca = ctx->CA;
        req.security_choice = ctx->security_choice;
        req.verification_choice = ctx->verification_choice;
        req.time_tag_valid = ctx->timeTag_valid;
        memcpy(req.time_tag, ctx->timeTag, sizeof(req.time_tag));
    }

    rsp.req = &req;
    rsp.data = out;
    rsp.capacity = capacity;
    rsp.length = 0;
    rsp.dar = DAR_SUCCESS;
    rsp.no_reply = 0;

    r = method(ctx->object_ctx, &req, &rsp);
    if (r < 0) {
        return (rsp.dar > 0) ? -(int)rsp.dar : -DAR_OTHERS_ERROR;
    }
    return (int)rsp.length;
}

/* Every object class goes through the product port; an unknown class is
 * rejected with the same DAR the legacy resource map returned. */
static int fr_get_object(void * instance, struct context_698_t *ctx,
                         uint32_t oad, struct fifo_t *cache)
{
    return fr_698_object_get(instance, ctx, oad, ctx->apdu_cache,
                             apdu_cache_getFree(cache), 0);
}

static int fr_get_one_object(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* cache = ctx->apdu;
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    uint8_t* p = cache->buf_ptr;
    uint32_t oad = mesg->id;
    uint16_t offset = 0;
    int r = 0;

    if (((mesg->ctrl & 0x7f) == 0x06) ||
        ((mesg->ctrl & 0x7f) == 0x07))
    {
        uint8_t type = apdu_rx[ctx->apdu_rx_offset++];
        if (type == 0x09)//octet-string
        {
            uint8_t octet_len = apdu_rx[ctx->apdu_rx_offset++];
            memcpy(p + cache->wr, apdu_rx+ctx->apdu_rx_offset, octet_len);
            ctx->apdu_rx_offset += octet_len;
            //todo write data
            p[cache->wr++] = 0x00;
        }
    }
    else
    {
        offset = cache->wr;
        p[cache->wr++] = 0x01;

        r = security_mode_word_check(instance, pipeline, 0, oad);
        if(r < 0){
            ctx->apdu_rx_offset += axdr_get_len(apdu_rx + ctx->apdu_rx_offset,
                                                fr_698_rx_remaining(ctx));
            p[offset] = 0x00;//DAR
            p[cache->wr++] = -r;
            return 1;
        }

        if(2 != ctx->timeTag_valid){
            r = fr_get_object(instance, ctx, oad, cache);
        }else{
            r = -DAR_TIME_TAG_INVALID;
        }
        if (r < 0)
        {
            p[offset] = 0x00;//DAR
            p[cache->wr++] = -r;
            //r = axdr_get_len(apdu_rx + ctx->apdu_rx_offset);
        }
        else
        {

            if (apdu_cache_getFree(cache) < r)
            {
                p[offset] = 0x00;//DAR
                p[cache->wr++] = DAR_BUFFER_OVERFLOW; //越界
            }
            else
            {
                ndv_memcopy((p + cache->wr), ctx->apdu_cache, r);
                cache->wr += r;//DAR
            }
        }
    }

    return 1;
}

static int __fr_handle_get_normal_request(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* cache = ctx->apdu;
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    uint8_t* p = cache->buf_ptr;
    uint16_t n = 0;

    uint8_t oad_n = mesg->oad_n;

    while (oad_n-- > 0)
    {
        if (apdu_cache_getFree(cache) > 6){
            mesg->id = buf_to_uint32_msb(apdu_rx+ctx->apdu_rx_offset);
            memcpy(p + cache->wr, apdu_rx+ctx->apdu_rx_offset, 4);
            cache->wr += 4;
            ctx->apdu_rx_offset += 4;

            if (fr_get_one_object(instance, pipeline, mesg) < 0)
            {
                return DAR_OTHERS_ERROR;
            }
            cache->wr += n;
        }
    }


    return 1;
}



static int __fr_handle_get_record_request(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);

    struct fifo_t* cache = ctx->apdu;
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    uint8_t* p = cache->buf_ptr;
    uint8_t oad_n = mesg->oad_n;
    uint32_t rcsd_list[(REQ_RCSD_MAXNUM+1)]; //个数 + n个OAD  //[0][]协议筛选  [1][]事件全关联对象
    struct rsd_info_t rsd_info;
    int ret, rsd_ret, rcsd_ret;

    while (oad_n-- > 0)
    {
        if (apdu_cache_getFree(cache) > 8) //待调整
        {
            nd_dl698_record_req_t req;
            nd_dl698_record_rsp_t rsp;
            uint16_t offset;
            uint16_t capacity;

            //OAD
            mesg->id = buf_to_uint32_msb(apdu_rx+ctx->apdu_rx_offset);
            memcpy(p + cache->wr, apdu_rx+ctx->apdu_rx_offset, 4);
            cache->wr += 4;
            ctx->apdu_rx_offset += 4;


            //RSD
            rsd_ret = rsd_decode(instance, pipeline, mesg->id, &rsd_info);
            if (rsd_ret < 0)
            {
                ctx->apdu_rx_offset += axdr_get_len(apdu_rx + ctx->apdu_rx_offset,
                                                fr_698_rx_remaining(ctx));
                p[cache->wr++] = 0x00; //rcsd
                p[cache->wr++] = 0x00;//DAR
                p[cache->wr++] = (uint8_t)-rsd_ret;
                return rsd_ret;
            }

            //RCSD
            rcsd_ret = rcsd_decode(instance, pipeline,mesg->id, rcsd_list);

            if(rsd_ret == 0)
            {
                p[cache->wr++] = 0x00;//DAR
                p[cache->wr++] = DAR_TYPE_NOT_MATCH;
                return -DAR_TYPE_NOT_MATCH;
            }

            if ((rcsd_ret < 0 ))
            {
                ctx->apdu_rx_offset += axdr_get_len(apdu_rx + ctx->apdu_rx_offset,
                                                fr_698_rx_remaining(ctx));
                p[cache->wr++] = 0x00;//DAR
                p[cache->wr++] = (uint8_t)-rcsd_ret;
                return rcsd_ret;  // 想返回dar  如何处理 ？？
            }

            //安全模式判断
            ret = security_mode_word_check(instance, pipeline, 0, mesg->id);
            if(ret < 0){
                ctx->apdu_rx_offset += axdr_get_len(apdu_rx + ctx->apdu_rx_offset,
                                                fr_698_rx_remaining(ctx));
                p[cache->wr++] = 0x00;//DAR
                p[cache->wr++] = (uint8_t)-ret;
                return ret;
            }

            //--------读取事件时 确认上报         - 读取失败也确认
            if ((mesg->id & 0xF0000000) == 0x30000000)
            {
                uint32_t record_index;
                uint8_t channel = (ctx->channel < FR_698_CHL_NUM) ? ctx->channel : 0;

                if ((check_record_table_oad__support(instance, mesg->id) >= 0)
                    && !((get_OAD_OI(mesg->id) == 0x3005)
                         && (get_OAD_Attribute(mesg->id) != 7))
                    && (nd_record_storage_save_index(ctx->record_storage,
                                                     mesg->id,
                                                     &record_index) >= 0))
                {
                    report_3320list_confirmed(instance, channel, mesg->id, 0, ctx);
                }
            }
            //--------

            offset = cache->wr++;
            capacity = apdu_cache_getFree(cache);
            if (capacity > 3) //预留 长度数据
            {
                capacity -= 3;
            }
            if ((ctx->security_choice == SECURITY_CHOICE_0_Plaintext)
                || (ctx->security_choice == SECURITY_CHOICE_1_Ciphertext))
            {
                if (capacity > Reserved_EsamENCode_Len) //预留 加密数据
                {
                    capacity -= Reserved_EsamENCode_Len;
                }
            }
            memset(&req, 0, sizeof(req));
            req.oad = mesg->id;
            req.selector = rsd_info.select;
            req.mode = rsd_info.mode;
            req.last_no = rsd_info.last_no;
            req.start_mark = rsd_info.start_mark;
            req.end_mark = rsd_info.end_mark;
            req.interval = rsd_info.interval;
            req.interval_special = rsd_info.interval_special;
            req.rcsd = &rcsd_list[1];
            req.rcsd_n = (uint8_t)rcsd_list[0];
            req.out = p + cache->wr;
            req.capacity = capacity;
            rsp.length = 0;
            rsp.dar = 0;

            ret = ctx->record_port->read(ctx->record_ctx, &req, &rsp);
            if (ret < 0)
            {
                p[offset] = 0;
                p[offset + 1] = (uint8_t)rsp.dar; // 无记录
                cache->wr += 1;
                return -DAR_OTHERS_ERROR;
            }
            p[offset] = 1;// 有记录
            cache->wr += rsp.length;
        }
    }

    return 1;
}

static int __fr_handle_get_next_request(void *, void *, nd_dl698_msg_t*)
{

    // 恢复上一个读取上下文信息

    //调用api获取内容
    //    return record_data_package(instance, oad, buf, rsd_info, rcsd_info,  ctx);
    //  ctx->next_que = 1; 几条
    //判断是否大于1800

    return 1;
}

static int __fr_handle_get_md5_request(void *, void *, nd_dl698_msg_t*)
{
    return 1;
}

static int __fr_handle_get_simplify_record_request(void *, void *, nd_dl698_msg_t*)
{
    return 1;
}

int fr_handle_get_request(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* cache = ctx->apdu;
    uint8_t data[16] = {0};
    uint8_t next_choice = 0;

    if(GET_Request != ctx->service){
        return 0;
    }

    switch (ctx->choice)
    {
        case GetRequestNormal:
        case GetRequestNormalList:
            ctx->next_index = 0;
            __fr_handle_get_normal_request(instance, pipeline, mesg);
            next_choice = 1;
            ctx->next_last_frm = 0;
            ctx->next_index2_frm = 0;
            break;
        case GetRequestRecord:
        case GetRequestRecordList:
            ctx->next_index = 0;
            __fr_handle_get_record_request(instance, pipeline, mesg);
            next_choice = 2;
            ctx->next_last_frm = 0;
            ctx->next_index2_frm = 0;
            break;
        case GetRequestNext:
            __fr_handle_get_next_request(instance, pipeline, mesg);
            ctx->next_index2_frm++;
            next_choice = ctx->next_choice;
            break;
        case GetRequestMD5:
            ctx->next_index = 0;
            __fr_handle_get_md5_request(instance, pipeline, mesg);
            break;
        case GetRequestSimplifyRecord:
            ctx->next_index = 0;
            __fr_handle_get_simplify_record_request(instance, pipeline, mesg);
            break;
        default:
            return -2;
            break;
    }

    if(1 == ctx->next_index){
        ctx->next_index1_frm=0;
        ctx->next_choice = next_choice;
        ctx->next_que = 1;
        if(0 == ctx->next_choice){
            ctx->next_que = 0;
        }
        data[0] = 0x85;
        data[1] = 0x05;
        data[2] = cache->buf_ptr[2];
        memcpy(data + 3, &ctx->next_last_frm, 5);
        memcpy(ctx->apdu->buf_ptr, data+5, 3);
        fifoBuf_update_rd(ctx->apdu, 5, 0);
        memcpy(ctx->apdu->buf_ptr + ctx->apdu->rd, data, 5);
    }
    return 1;
}
