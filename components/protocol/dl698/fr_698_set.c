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
    uint8_t list = 1;
    uint8_t *apdu = ctx->apdu_d_rx + ctx->apdu_rx_offset;

    if (ctx->choice > 3)
    {
        return -1;
    }

    if ((ctx->choice == SetRequestNormalList) ||
        (ctx->choice == SetActionThenGetRequestNormalList))
    {
        len += axdr_decode(TYPE_octet_string, apdu, &tmp_num);
        list = (uint8_t)tmp_num;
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
        if (ctx->choice == SetActionThenGetRequestNormalList)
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

/* SET/ACTION answer: the product encodes into the cache, the DAR byte is
 * written in front of it, and an ACTION adds its result byte. */
static int fr_set_object(struct context_698_t *ctx, uint8_t access, uint32_t oad,
                         struct fifo_t *cache)
{
    uint8_t no_reply = 0;
    int r;

    r = fr_698_object_call(ctx, access, oad, cache->buf_ptr + cache->wr,
                           apdu_cache_getFree(cache), 0, &no_reply);
    if (r < 0) {
        return r;
    }
    if (no_reply) {
        ctx->resp_choice = 1;
    }
    cache->wr += (uint16_t)r;
    return 0;
}

static int support_broadcast_addr_cmd_check(uint8_t cmd, uint32_t oad)
{
    if (cmd != ACTION_Request) {
        return -1;
    }
    switch (oad) {
    case 0x40007f00: //广播校时
    case 0xf2077f00: //多功能端子投切
    case 0x50000300: //瞬时冻结触发
        return 1;
    default:
        return -1;
    }
}

int fr_handle_set_action_request(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* cache = ctx->apdu;
    uint8_t* p = cache->buf_ptr;
    uint8_t* rx = ctx->apdu_d_rx;
    uint16_t offset = 0;
    uint8_t oad_n = mesg->oad_n;
    int r = 0;

    while (oad_n-- > 0)
    {
        uint16_t item_offset;
        uint32_t get_oad;

        mesg->id = buf_to_uint32_msb(rx + ctx->apdu_rx_offset);
        memcpy(p + cache->wr, rx + ctx->apdu_rx_offset, 4);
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

        item_offset = cache->wr;
        r = security_mode_word_check(instance, pipeline,
                                     (ACTION_Request == ctx->service) ? 2 : 1,
                                     mesg->id);
        if(r < 0)
        {
            p[cache->wr++] = (uint8_t)-r;
            if(ACTION_Request == ctx->service)
            {
                p[cache->wr++] = 0;
            }
            r = axdr_get_len(rx + ctx->apdu_rx_offset,
                             fr_698_rx_remaining(ctx));
        }
        else
        {
            r = (2 != ctx->timeTag_valid)
                ? fr_set_object(ctx,
                                (ACTION_Request == ctx->service)
                                    ? ND_DL698_ACCESS_ACTION
                                    : ND_DL698_ACCESS_SET,
                                mesg->id, cache)
                : -DAR_TIME_TAG_INVALID;
            if (r < 0)
            {
                p[cache->wr++] = (uint8_t)-r;//DAR
                if(ACTION_Request == ctx->service){
                    p[cache->wr++] = 0;
                }
                r = axdr_get_len(rx + ctx->apdu_rx_offset,
                                 fr_698_rx_remaining(ctx));
            }
            else
            {
                if(cache->wr > item_offset)
                {
                    p[item_offset++] = 0;
                    if(ACTION_Request == ctx->service){
                        p[item_offset++] = 1;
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

        if(r >= 0)
            ctx->apdu_rx_offset += r;

        if(SetActionThenGetRequestNormalList == ctx->choice)
        {
            get_oad = buf_to_uint32_msb(rx + ctx->apdu_rx_offset);
            memcpy(p + cache->wr, rx + ctx->apdu_rx_offset, 4);
            cache->wr += 4;
            ctx->apdu_rx_offset += 4;

            ctx->apdu_rx_offset++;
            //延时

            r = security_mode_word_check(instance, pipeline, 0, get_oad);
            if(r < 0)
            {
                ctx->apdu_rx_offset += axdr_get_len(rx + ctx->apdu_rx_offset,
                                                    fr_698_rx_remaining(ctx));
                p[offset] = 0x00;//DAR
                p[cache->wr++] = (uint8_t)-r;
                return 1;
            }

            offset = cache->wr;
            p[cache->wr++] = 0x01;

            r = fr_698_object_call(ctx, ND_DL698_ACCESS_GET, get_oad,
                                   p + cache->wr, apdu_cache_getFree(cache),
                                   1, NULL);
            if (r < 0)
            {
                p[offset] = 0x00;//DAR
                p[cache->wr++] = (uint8_t)-r;
            }
            else
            {
                cache->wr += (uint16_t)r;//DAR
            }
        }
    }
    return 1;
}
