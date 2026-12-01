#include "application/adapters/dl645/fr_645_pack.h"
#include <string.h>
#include "application/adapters/dl645/fr_645_context.h"
#include "components/core/fifo/fifo.h"
#include "components/core/types/utils.h"
#include "components/core/ports/pipeline_view.h"

int __update_cs(void* pctx, uint8_t* byte)
{
    struct context_645_t* ctx = pctx;
    ctx->tx_len++;
    ctx->cs += *byte;
    return 0;
}
int __update_scrambler_and_cs(void* pctx, uint8_t* byte)
{
    struct context_645_t* ctx = pctx;
    ctx->tx_len++;
    *byte += 0x33;
    ctx->cs += *byte;
    return 0;
}
static int __pack_apdu_byte_645(void* pctx, uint8_t* byte)
{
    void * pipeline = pctx;
    struct context_645_t* ctx = (struct context_645_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* fifo = (struct fifo_t*)(struct fifo_t*)nd_pipeline_out_queue(pipeline);

    append_byte(fifo, *byte, __update_scrambler_and_cs, ctx);
    return 0;
}
int fr_pack_645_apdu(void *, void * pipeline, nd_dl645_msg_t* mesg)
{
    struct context_645_t* ctx = (struct context_645_t*)nd_pipeline_ctx(pipeline);
    if (ctx == NULL) {
        return 0;
    }
    fifo_popData(&ctx->apdu, mesg->len, __pack_apdu_byte_645, pipeline);
    return 1;
}
int fr_pack_645_head(void * instance, void * pipeline, nd_dl645_msg_t* mesg)
{
    struct context_645_t* ctx = (struct context_645_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* fifo = (struct fifo_t*)nd_pipeline_out_queue(pipeline);
    if (ctx == NULL) {
        return 0;
    }
    if (fifo == NULL) {
        return 0;
    }
    (void)instance;
    ctx->cs = 0;
    ctx->tx_len = 0;
    uint8_t buf[6];


    for(int i = 0; i < 4; i ++){
        fifoBuf_putByte(fifo, 0xfe);
    }
    append_byte(fifo, 0x68, __update_cs, ctx);
    //todo ��ַת��
    if (mesg->ctrl == 0x08)
    {
        memset(buf, 0x99, 6);
    }
    else if (mesg->ctrl == 0x13)
    {
        memset(buf, 0xAA, 6);
    }
    else
    {
        memcpy(buf, ctx->tsa, 6);
        //memcpy(buf, &msta_context.addr, 6);
    }
    append_data(fifo, buf, 6, __update_cs, ctx);
    append_byte(fifo, 0x68, __update_cs, ctx);
    return 1;
}
int fr_pack_645_data(void * instance, void * pipeline, nd_dl645_msg_t* mesg)
{
    struct context_645_t* ctx = (struct context_645_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* fifo = (struct fifo_t*)(struct fifo_t*)nd_pipeline_out_queue(pipeline);
    if (ctx == NULL) {
        return 0;
    }
    if (fifo == NULL) {
        return 0;
    }
    (void)instance;
    uint8_t len = mesg->len;

    if ((ctx->segment_tx) && (ctx->segment_tx_no != 0)) //后续帧情况下 发帧序号
    {
        len = mesg->len + 1;
    }


    append_byte(fifo, mesg->ctrl, __update_cs, ctx);
    append_byte(fifo, len, __update_cs, ctx);

    if(mesg->len)
        fr_pack_645_apdu(instance, pipeline, mesg);

    //append_data(fifo, ctx->apdu_tx, mesg->len, __update_scrambler_and_cs, ctx);

    if ((ctx->segment_tx)&&(ctx->segment_tx_no != 0)) //后续帧情况下 发帧序号
    {
        append_data(fifo, &ctx->segment_tx_no, 1, __update_scrambler_and_cs, ctx);
    }

    return 1;
}
int fr_pack_645_tail(void *, void * pipeline, nd_dl645_msg_t*)
{
    struct context_645_t* ctx = (struct context_645_t*)nd_pipeline_ctx(pipeline);
    struct fifo_t* fifo = (struct fifo_t*)nd_pipeline_out_queue(pipeline);
    if (ctx == NULL) {
        return 0;
    }
    if (fifo == NULL) {
        return 0;
    }
    fifoBuf_putByte(fifo, ctx->cs);
    fifoBuf_putByte(fifo, 0x16);
    ctx->tx_len += 2;
    return 1;
}
