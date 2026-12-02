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
    uint16_t tmp_num = 1, rsd_len, rcsd_len;
    uint8_t *apdu = ctx->apdu_d_rx + ctx->apdu_rx_offset;
    uint8_t *p = apdu;
    uint8_t list = 1;
    int i;

    if (ctx->choice > GetRequestNext){
        return -1;
    }
    if (GetRequestNext == ctx->choice){
        p += 2;
    }else{
        if ((ctx->choice == GetRequestNormalList) ||
            (ctx->choice == GetRequestRecordList)){
            p += axdr_decode(TYPE_octet_string, p, &tmp_num);
            list = (uint8_t)tmp_num;
        }
        for (i = 0; i < list; i++){
            if ((uint16_t)(p - apdu) + 4 > fr_698_rx_remaining(ctx)){
                return -1;
            }
            p += 4;
            if ((ctx->choice == GetRequestRecord) ||
                (ctx->choice == GetRequestRecordList)){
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

/* Class OI to port method. GET may read energy and demand; SET/ACTION may
 * not, so the shared switch guards those two entries by access. */
static nd_dl698_object_fn fr_object_method(const nd_dl698_object_port_t *port,
                                           uint8_t access, uint8_t oia1)
{
    switch (oia1) {
    case 0x0:
        return (ND_DL698_ACCESS_GET == access) ? port->energy : NULL;
    case 0x1:
        return (ND_DL698_ACCESS_GET == access) ? port->demand : NULL;
    case 0x2:
    case 0x4:
        return port->parameter;
    case 0x3:
        return port->event;
    case 0x5:
        return port->freeze;
    case 0x6:
    case 0xE:
        return port->monitor;
    case 0x7:
    case 0xF:
        return port->other;
    case 0x8:
        return port->control;
    default:
        return NULL;
    }
}

/* One product-port round trip for GET, SET and ACTION. GET answers into out
 * and returns its length; SET/ACTION pass the request tail as data. An
 * unknown class keeps the legacy DAR of its direction. */
int fr_698_object_call(struct context_698_t *ctx, uint8_t access, uint32_t oad,
                       uint8_t *out, uint16_t capacity, uint8_t no_context,
                       uint8_t *no_reply)
{
    nd_dl698_object_fn method = NULL;
    nd_dl698_object_req_t req;
    nd_dl698_object_rsp_t rsp;
    int r;

    if (ctx->object_port != NULL) {
        method = fr_object_method(ctx->object_port, access, get_OAD_OIA1(oad));
    }
    if (method == NULL) {
        return (ND_DL698_ACCESS_GET == access) ? -DAR_OBJECT_NOT_EXIST
                                               : -DAR_RW_REJECT;
    }

    memset(&req, 0, sizeof(req));
    req.oad = oad;
    req.oid = get_OAD_OI(oad);
    req.access = access;
    req.ca = 0xFF;
    req.no_context = no_context;
    if (ND_DL698_ACCESS_GET != access) {
        req.data = ctx->apdu_d_rx + ctx->apdu_rx_offset;
        req.data_len = fr_698_rx_remaining(ctx);
    }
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
    if (no_reply != NULL) {
        *no_reply = rsp.no_reply;
    }
    return (int)rsp.length;
}

/* GET-Request-Normal[List]: echo the OAD, reserve the result byte, then the
 * product answer or its DAR. */
static int fr_get_normal(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* cache = ctx->apdu;
    uint8_t* p = cache->buf_ptr;
    uint8_t* rx = ctx->apdu_d_rx;
    int r;

    while (mesg->oad_n-- > 0)
    {
        uint16_t offset;

        if (apdu_cache_getFree(cache) <= 6){
            continue;
        }
        mesg->id = buf_to_uint32_msb(rx + ctx->apdu_rx_offset);
        memcpy(p + cache->wr, rx + ctx->apdu_rx_offset, 4);
        cache->wr += 4;
        ctx->apdu_rx_offset += 4;

        offset = cache->wr;
        p[cache->wr++] = 0x01;
        r = security_mode_word_check(instance, pipeline, 0, mesg->id);
        if(r < 0){
            ctx->apdu_rx_offset += axdr_get_len(rx + ctx->apdu_rx_offset,
                                                fr_698_rx_remaining(ctx));
            p[offset] = 0x00;//DAR
            p[cache->wr++] = (uint8_t)-r;
            continue;
        }

        r = (2 != ctx->timeTag_valid)
            ? fr_698_object_call(ctx, ND_DL698_ACCESS_GET, mesg->id,
                                 ctx->apdu_cache, apdu_cache_getFree(cache),
                                 0, NULL)
            : -DAR_TIME_TAG_INVALID;
        if (r < 0)
        {
            p[offset] = 0x00;//DAR
            p[cache->wr++] = (uint8_t)-r;
        }
        else if (apdu_cache_getFree(cache) < (uint16_t)r)
        {
            p[offset] = 0x00;//DAR
            p[cache->wr++] = DAR_BUFFER_OVERFLOW;
        }
        else
        {
            ndv_memcopy((p + cache->wr), ctx->apdu_cache, (uint16_t)r);
            cache->wr += (uint16_t)r;
        }
    }

    return 1;
}

/* Skip the rest of the failed field and write the DAR tail. Callers that
 * already echoed an RCSD placeholder write it before calling. */
static int record_request_fail(struct context_698_t *ctx, struct fifo_t *cache,
                               uint8_t *p, int result)
{
    ctx->apdu_rx_offset += axdr_get_len(ctx->apdu_d_rx + ctx->apdu_rx_offset,
                                        fr_698_rx_remaining(ctx));
    p[cache->wr++] = 0x00;//DAR
    p[cache->wr++] = (uint8_t)-result;
    return result;
}

/* GET-Request-Record[List]: decode the selection in the protocol, let the
 * product read the records, then flag the package or its DAR. */
static int fr_get_record(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* cache = ctx->apdu;
    uint8_t* p = cache->buf_ptr;
    uint8_t* rx = ctx->apdu_d_rx;
    uint32_t rcsd_list[(REQ_RCSD_MAXNUM+1)];
    struct rsd_info_t rsd_info;
    int rsd_ret, ret;

    while (mesg->oad_n-- > 0)
    {
        nd_dl698_record_req_t req;
        nd_dl698_record_rsp_t rsp;
        uint16_t offset;
        uint16_t capacity;

        if (apdu_cache_getFree(cache) <= 8){
            continue;
        }
        mesg->id = buf_to_uint32_msb(rx + ctx->apdu_rx_offset);
        memcpy(p + cache->wr, rx + ctx->apdu_rx_offset, 4);
        cache->wr += 4;
        ctx->apdu_rx_offset += 4;

        rsd_ret = rsd_decode(instance, pipeline, mesg->id, &rsd_info);
        if (rsd_ret < 0)
        {
            p[cache->wr++] = 0x00; //rcsd
            return record_request_fail(ctx, cache, p, rsd_ret);
        }
        ret = rcsd_decode(instance, pipeline, mesg->id, rcsd_list);
        if (0 == rsd_ret)
        {
            p[cache->wr++] = 0x00;//DAR
            p[cache->wr++] = DAR_TYPE_NOT_MATCH;
            return -DAR_TYPE_NOT_MATCH;
        }
        if (ret < 0)
        {
            return record_request_fail(ctx, cache, p, ret);
        }

        ret = security_mode_word_check(instance, pipeline, 0, mesg->id);
        if(ret < 0){
            return record_request_fail(ctx, cache, p, ret);
        }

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

        offset = cache->wr++;
        capacity = apdu_cache_getFree(cache);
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

        if (ctx->record_port->read(ctx->record_ctx, &req, &rsp) < 0)
        {
            p[offset] = 0;
            p[offset + 1] = (uint8_t)rsp.dar;
            cache->wr += 1;
            return -DAR_OTHERS_ERROR;
        }
        p[offset] = 1;
        cache->wr += rsp.length;
    }

    return 1;
}

int fr_handle_get_request(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);

    if(GET_Request != ctx->service){
        return 0;
    }

    switch (ctx->choice)
    {
        case GetRequestNormal:
        case GetRequestNormalList:
            fr_get_normal(instance, pipeline, mesg);
            return 1;
        case GetRequestRecord:
        case GetRequestRecordList:
            fr_get_record(instance, pipeline, mesg);
            return 1;
        case GetRequestNext:
        case GetRequestMD5:
        case GetRequestSimplifyRecord:
            return 1;
        default:
            return -2;
    }
}
