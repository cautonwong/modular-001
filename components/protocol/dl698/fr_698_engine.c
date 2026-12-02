#include <stdbool.h>
#include "components/core/fifo/fifo.h"
#include "fr_698.h"
#include "components/core/ports/meter_base.h"
#include "fr_698_internal.h"
#include "components/core/types/utils.h"
#include "components/core/ports/pipeline_view.h"
#include <string.h>

int fr_ctx_clear(void *, void * pipeline, nd_dl698_msg_t*)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    ctx->apdu_len_valid = 0;
    ctx->segment_tx_phase = ND698_SEG_TX_IDLE;
    ctx->resp_choice = 0;
    ctx->err_n = 0;
    ringbuffer_clear(ctx->apdu);
    ctx->apdu_rx_offset = 0;
    return 0;
}

int fr_rx_698_entry(void *, void * pipeline, nd_dl698_msg_t*)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* fifo = (struct fifo_t*)(struct fifo_t*)nd_pipeline_in_queue(pipeline);
    ctx->rx_phase = ND698_RX_HEADER;
#ifdef __DEBUG_LOG__
    uint16_t val_rd = fifo->rd;
    uint16_t val_wr = fifo->wr;
#endif
    int r = ringbuffer_filter(fifo, nd698_frame_match_byte, ctx);
    if (r > 0){
        n_assert(r == ctx->min_len + 2);
#ifdef WIN32
        log_hex(fifo->buf_ptr + fifo->rd, fifo->wr - fifo->rd);
#endif
        return 1;
    }
#ifdef __DEBUG_LOG__
    uint8_t i = 0;
    log_err("rd:%d, wr:%d, phase=%d, err_type=%d, r=%d.\n", val_rd, val_wr, ctx->rx_phase, ctx->err_type, r);
    for(i =0; i<4; i++){
        log_hex(fifo->buf_ptr+128*i, 128);
    }
    log_hex(fifo->buf_ptr+128*i, 32);
#endif
    return r;
}

int __fr_send_handle(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    uint8_t data[2]={0};
    uint16_t apdu_send_max = 512;
    uint16_t apdu_len = fifoBuf_getUsed(ctx->apdu);
    uint8_t channel = 0, cilent_index = 0;
    struct connect_request_t connect;

    if((ctx)&&(ctx->channel < FR_698_CHL_NUM))
    {
        channel = ctx->channel;
    }

    if (CA_TYPE_TER(ctx->CA))
    {
        cilent_index = 1;
    }
    else
    {
        cilent_index = 0;
    }


    if(0 != nd_mb_get_connect_timeout(instance, channel, cilent_index))
    {
        ndv_memcopy(&connect, ctx->cfg_connect, sizeof(connect));
    }
    else
    {
        connect = get_default_connect_para(channel);
    }

    apdu_send_max = connect.send_frm_size;


    if (apdu_len > 0){
        mesg->len = nd698_segment_tx_step(ctx, apdu_len, apdu_send_max);

        if(ctx->segment_tx_phase != ND698_SEG_TX_IDLE){
            data[0] = (uint8_t)(ctx->segment_tx_no);
            data[1] = (uint8_t)(ctx->segment_tx_no >> 8);
            fifoBuf_update_rd(ctx->apdu, 2, 0);
            mesg->len+=2;
            memcpy(ctx->apdu->buf_ptr + ctx->apdu->rd, data, 2);
        }
        fr_rx_698_end(instance, pipeline, mesg);
        if (apdu_len <= apdu_send_max){
            ringbuffer_clear(ctx->apdu);
            ctx->segment_tx_no = 0;
            ctx->segment_tx_phase = ND698_SEG_TX_IDLE;
        }
    }
    return 0;
}

int fr_tx_698_entry(void * instance, void * pipeline, nd_dl698_msg_t* mesg)
{
    struct context_698_t* ctx = (struct context_698_t*)nd_pipeline_ctx(pipeline);
    int len = 0;
    //client  或者 主动上报 或者 延时读取发送
    if ((mesg->len >= 4) && (mesg->payload != NULL)){

        uint8_t *payload = mesg->payload;

        ctx->ctrl = 0x83;
        ctx->CA = 0x00;
        ctx->SA = 0x05;
        ctx->addr[0] = 0x08;
        {
            uint8_t tsa[16] = {0};
            nd_mb_get_tsa(instance, tsa, SA_LEN(ctx->SA) + 1);
            mem_swap_cpy(ctx->addr, tsa, SA_LEN(ctx->SA) + 1);
        }
        mesg->from = FR_698_PID_PLC_TX;
        mesg->len = (uint16_t)((payload[2]<<8) + payload[3]);

        if(mesg->len){
            if((len = get_report_apdu(instance, pipeline, mesg)) > 0)
            {
                fr_pack_698_head(instance, pipeline, mesg);
                ringbuffer_clear(ctx->apdu);
                fifoBuf_putData(ctx->apdu, ctx->apdu_cache, mesg->len);

                fr_pack_698_apdu(instance, pipeline, mesg);
            }
            else
            {
                return 0;
            }
        }
        fr_pack_698_tail(instance, pipeline, mesg);
    }

    return 0;
}
