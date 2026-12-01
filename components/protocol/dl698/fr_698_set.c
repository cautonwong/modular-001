#include <stdbool.h>
#include "components/core/fifo/fifo.h"
#include "fr_698.h"
#include "fr_698_internal.h"
#include "fr_698_esam.h"
#include "components/core/types/utils.h"
#include "components/core/ports/pipeline_view.h"
#include <string.h>

#define SetRequestNormal            1
#define SetRequestNormalList        2
#define SetActionThenGetRequestNormalList 3

#define ActionRequestNormal             1
#define ActionRequestNormalList         2
#define ActionThenGetRequestNormalList  3




int get_SET_and_ACTION_Request_len(void *, void * pipeline, nd_dl698_msg_t*)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    int len = 0;
    int i = 0;
    uint16_t tmp_num = 1, axdr_len = 0;
    uint8_t list = 0;
    uint8_t *apdu = ctx->apdu_d_rx + ctx->apdu_rx_offset;

    if (ctx->choice > 3)
    {
        return -1;
    }

    list = 1;
    if ((ctx->choice == 0x02) || (ctx->choice == 0x03))
    {
        len += axdr_decode(TYPE_octet_string, apdu, &tmp_num);  
        list = tmp_num;
        //list = apdu[0];
        //len = 1;
    }
    for (i = 0; i < list; i++)
    {
        if (len + 4 > (int)fr_698_rx_remaining(ctx))
        {
            return -1;
        }
        len += 4;
        axdr_len = axdr_get_len(apdu + len,
                (uint16_t)(fr_698_rx_remaining(ctx) - (uint16_t)len));
        if (axdr_len == 0)
        {
            return -1;
        }
        len += axdr_len;
        if (ctx->choice == 0x03)
        {
            if (len + 5 > (int)fr_698_rx_remaining(ctx))
            {
                return -1;
            }
            len += 5;
        }
    }
    return len;
}

static nd_dl698_object_fn fr_set_port_method(const nd_dl698_object_port_t *port,
                                             uint8_t oia1)
{
    switch (oia1) {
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

/* SET and ACTION objects served by the product port go through it. Every
 * other class keeps the legacy resource map until its own call site lands. */
static int fr_set_object(void * instance, struct context_698_t *ctx,
                         uint8_t access, uint32_t oad, struct fifo_t *cache)
{
    const nd_dl698_object_port_t *port = ctx->object_port;
    nd_dl698_object_fn method = NULL;
    nd_dl698_object_req_t req;
    nd_dl698_object_rsp_t rsp;
    int r;

    if (port != NULL) {
        method = fr_set_port_method(port, get_OAD_OIA1(oad));
    }
    if (method == NULL) {
        if (access == ND_DL698_ACCESS_ACTION) {
            return fr_698_action(instance, oad,
                                 ctx->apdu_d_rx + ctx->apdu_rx_offset,
                                 fr_698_rx_remaining(ctx), (void *)ctx);
        }
        return fr_698_set(instance, oad, ctx->apdu_d_rx + ctx->apdu_rx_offset,
                          fr_698_rx_remaining(ctx), (void *)ctx);
    }

    req.oad = oad;
    req.oid = get_OAD_OI(oad);
    req.data = ctx->apdu_d_rx + ctx->apdu_rx_offset;
    req.data_len = fr_698_rx_remaining(ctx);
    req.access = access;
    req.selector = 0;
    req.channel = ctx->channel;
    req.sa = ctx->SA;
    req.ca = ctx->CA;
    req.security_choice = ctx->security_choice;
    req.verification_choice = ctx->verification_choice;
    req.time_tag_valid = ctx->timeTag_valid;
    memcpy(req.time_tag, ctx->timeTag, sizeof(req.time_tag));
    req.no_context = 0;

    rsp.req = &req;
    rsp.data = cache->buf_ptr + cache->wr;
    rsp.capacity = apdu_cache_getFree(cache);
    rsp.length = 0;
    rsp.dar = DAR_SUCCESS;
    rsp.no_reply = 0;

    r = method(ctx->object_ctx, &req, &rsp);
    if (r < 0) {
        return (rsp.dar > 0) ? -(int)rsp.dar : -DAR_OTHERS_ERROR;
    }
    if (rsp.no_reply) {
        ctx->resp_choice = 1;
    }
    cache->wr += rsp.length;
    return 0;
}

static int __fr_handle_one_object(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    struct fifo_t* cache = ctx->apdu;
    uint8_t* p = cache->buf_ptr;
    uint32_t oad = mesg->id;
    uint16_t offset = 0;
    uint8_t req_type = 0;
    int r = 0;

    if ((mesg->ctrl & 0x7f) == 0x09)
    {
        uint8_t type = apdu_rx[ctx->apdu_rx_offset++];
        if (type == 0x09)//octet-string
        {
            uint8_t octet_len = apdu_rx[ctx->apdu_rx_offset++];
            memcpy(p + cache->wr, apdu_rx+ctx->apdu_rx_offset, octet_len);
            ctx->apdu_rx_offset += octet_len;
            p[cache->wr++] = 0x00;
        }
    }
    else
    {
        //if (oad->coder->size() > fifoBuf_getFree(cache))
        {
            //return -1;
        }
        offset = cache->wr;

        if(ACTION_Request == ctx->service)
            req_type = 2;
        if(SET_Request == ctx->service)
            req_type = 1;
        
        r = security_mode_word_check(instance, pipeline, req_type, oad);
        if(r < 0)
        {
            //ctx->apdu_rx_offset += axdr_get_len(apdu_rx + ctx->apdu_rx_offset);
            p[cache->wr++] = -r;
            if(ACTION_Request == ctx->service)
            {
                p[cache->wr++] = 0;
            }
            r = axdr_get_len(apdu_rx + ctx->apdu_rx_offset,
                             fr_698_rx_remaining(ctx));
            return r;
        }  
        
        if(2 != ctx->timeTag_valid){
            r = fr_set_object(instance, ctx,
                              (ACTION_Request == ctx->service)
                                  ? ND_DL698_ACCESS_ACTION
                                  : ND_DL698_ACCESS_SET,
                              oad, cache);
        }else{
            //app_handle_timeTag_invalid(instance, oad);
            r = -DAR_TIME_TAG_INVALID;
        }
        
        //cache->wr = offset;
        if (r < 0)
        {
            p[cache->wr++] = -r;//DAR
            if(ACTION_Request == ctx->service){
                p[cache->wr++] = 0;
            }
            r = axdr_get_len(apdu_rx + ctx->apdu_rx_offset,
                             fr_698_rx_remaining(ctx));
        }
        else
        {
            if(cache->wr > offset)
            {
                p[offset++] = 0;
                if(ACTION_Request == ctx->service){
                    p[offset++] = 1;
                }
            }
            else
            {
                p[cache->wr++] = 0;
                if(ACTION_Request == ctx->service){
                    p[cache->wr++] = 0;
                }
            }
            fr_698_MeterWr_program_judge(instance, pipeline, mesg); //编程记录
        }
    }

    return r;
}


const uint32_t support_broadcast_action_cmd_tab[] =
{
    0x40007f00, //广播校时
    0xf2077f00, //多功能端子投切
    0x50000300, //瞬时冻结触发
};


int support_broadcast_addr_cmd_check(uint8_t cmd, uint32_t oad)
{
    uint8_t i, number;
    const uint32_t *p;

    if (cmd == ACTION_Request)
    {
        p = support_broadcast_action_cmd_tab;
        number = (sizeof(support_broadcast_action_cmd_tab) / sizeof(support_broadcast_action_cmd_tab[0]));
    }
    else
    {
        return -1;
    }

    for (i = 0; i < number; i++)
    {
        if (oad == *p)
        {
            return 1;
        }

        p++;
    }

    return -1;
}



int fr_handle_set_action_request(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint8_t *apdu_rx = ctx->apdu_d_rx;
    struct fifo_t* cache = ctx->apdu;
    uint8_t* p = cache->buf_ptr;

    uint32_t get_oad = 0;
    uint16_t offset = 0;
    uint8_t oad_n = mesg->oad_n;
    int r = 0;

    while (oad_n-- > 0)
    {
        //apdu分帧处理
       // if (fifoBuf_getFree(cache) < size(oad))
        {
            //omd
            mesg->id = buf_to_uint32_msb(apdu_rx+ctx->apdu_rx_offset);
            memcpy(p + cache->wr, apdu_rx+ctx->apdu_rx_offset, 4);
            cache->wr += 4;
            ctx->apdu_rx_offset += 4;


            if (3 == get_addr_type(ctx->SA)) 
            {
                r = support_broadcast_addr_cmd_check(ctx->service, mesg->id);
                if (r < 0)
                {
                    return -DAR_RW_REJECT;
                }
            }

            r = __fr_handle_one_object(instance, pipeline, mesg);
            if(r >= 0)
                ctx->apdu_rx_offset += r;

            if(SetActionThenGetRequestNormalList == ctx->choice)
            {
                get_oad = buf_to_uint32_msb(apdu_rx+ctx->apdu_rx_offset);
                memcpy(p + cache->wr, apdu_rx+ctx->apdu_rx_offset, 4);
                cache->wr += 4;
                ctx->apdu_rx_offset += 4;
            
                ctx->apdu_rx_offset++;
                //延时                
                
                r = security_mode_word_check(instance, pipeline, 0, get_oad);
                if(r < 0)
                {
                    ctx->apdu_rx_offset += axdr_get_len(apdu_rx + ctx->apdu_rx_offset,
                                                        fr_698_rx_remaining(ctx));
                    p[offset] = 0x00;//DAR
                    p[cache->wr++] = -r;
                    return 1;
                }  
                
                offset = cache->wr;
                p[cache->wr++] = 0x01;
                
                r = fr_698_get(instance, get_oad, p+cache->wr, 0, NULL);
                if (r < 0)
                {
                    p[offset] = 0x00;//DAR
                    p[cache->wr++] = -r;
                    //r = axdr_get_len(apdu_rx + ctx->apdu_rx_offset);
                }
                else
                {
                    cache->wr += r;//DAR
                }
        
            }
        }
    }
    return 1;
}
