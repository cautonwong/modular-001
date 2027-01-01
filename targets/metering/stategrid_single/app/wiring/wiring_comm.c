#include "wiring_stategrid.h"

#include <string.h>

#include "targets/metering/stategrid_single/app/uart_timeout.h"
#include "cpu_surport.h"
#include "targets/metering/stategrid_single/app/pids.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
void stategrid_comm_publish_event(stategrid_context_t *instance, nd_event_topic_t topic)
{
    (void)instance;
    (void)topic;
}

void stategrid_comm_publish_power_event(stategrid_context_t *instance, uint8_t on)
{
    (void)instance;
    (void)on;
}

int stategrid_wiring_comm_buffers(stategrid_context_t *ctx)
{
#ifndef __arm__
    uint8_t *buf;
    buf = nd_malloc(ctx, control_block_cache, 4);
    if (buf == NULL) return -1;
    fifoBuf_init(&ctx->pipe_rtc, buf, 4);
    buf = nd_malloc(ctx, control_block_cache, 8);
    if (buf == NULL) return -1;
    fifoBuf_init(&ctx->pipe_key, buf, 8);
#endif
#ifdef __arm__
    ctx->apdu_cache = (uint8_t *)ctx + STG_RAM_OFF_CACHE;
#else
    ctx->apdu_cache = nd_malloc(ctx, control_block_cache, STG_698_APDU_CACHE_SIZE);
    if (ctx->apdu_cache == NULL) return -1;
#endif
    return 0;
}

int stategrid_wiring_comm_698_block(stategrid_context_t *ctx)
{
#ifdef __arm__
    uint8_t *base = (uint8_t *)ctx + STG_RAM_OFF_698;
    ctx->dl698_scratch = base;
    base += STG_ALIGN4(STG_698_SCRATCH_SIZE);
    ctx->dl698_tx = base;
    base += STG_ALIGN4(STG_698_TX_SIZE);
    ctx->dl698_work = (nd698_apdu_work_t *)(void *)base;
    base += STG_ALIGN4(sizeof(nd698_apdu_work_t));
    ctx->dl698_work->apdu = base;
    ctx->dl698_work->apdu_cap = STG_698_WORK_BUFFER_SIZE;
    base += STG_ALIGN4(STG_698_WORK_BUFFER_SIZE);
    ctx->dl698_work->response = base;
    ctx->dl698_work->response_cap = STG_698_WORK_BUFFER_SIZE;
#else
    static const uint16_t sizes[5] = {
        STG_698_SCRATCH_SIZE, STG_698_TX_SIZE,
        sizeof(nd698_apdu_work_t),
        STG_698_WORK_BUFFER_SIZE, STG_698_WORK_BUFFER_SIZE,
    };
    uint8_t *p[5];
    for (uint8_t i = 0; i < 5; i++) {
        p[i] = nd_malloc(ctx, control_block_698_name, sizes[i]);
        if (p[i] == NULL) return -1;
    }
    ctx->dl698_scratch = p[0];
    ctx->dl698_tx = p[1];
    ctx->dl698_work = (nd698_apdu_work_t *)p[2];
    ctx->dl698_work->apdu = p[3];
    ctx->dl698_work->apdu_cap = STG_698_WORK_BUFFER_SIZE;
    ctx->dl698_work->response = p[4];
    ctx->dl698_work->response_cap = STG_698_WORK_BUFFER_SIZE;
#endif
    return 0;
}

int stategrid_wiring_comm_645_block(stategrid_context_t *ctx)
{
    (void)ctx;
    return 0;
}

int stategrid_wiring_comm_bus(stategrid_context_t *ctx)
{
    (void)ctx;
#ifndef __arm__
    stategrid_board_state_t *board = stategrid_board_root();
    board->app.bus = nd_bus_init(&board->app.bus_storage);
    if (board->app.bus == NULL)
    {
        return -1;
    }
#endif
    return 0;
}

int fr_uart_timeout(void *ctx, uint8_t pid)
{
    stategrid_context_t *context = ctx;
    uint8_t index;

    if (pid == STG_PID_RX_698) {
        index = 0;
    } else if (pid == STG_PID_PLC_RX_698) {
        index = 1;
    } else if (pid == STG_PID_IR_RX_698) {
        index = 2;
    } else {
        return 1;
    }

#ifdef __arm__
    uint8_t bit = (uint8_t)(1u << index);
    if (context->irq_bits & bit) {
        context->irq_bits &= (uint8_t)~bit;
        return 1;
    }
    return 0;
#else
    if (fifoBuf_getUsed(&context->pipe_uart[index]) > 0) {
        uint8_t byte = (uint8_t)fifoBuf_getByte(&context->pipe_uart[index]);

        if (IRQ_UART_RX_TM_OUT == byte) {
            return 1;
        }
    }
    return 0;
#endif
}
