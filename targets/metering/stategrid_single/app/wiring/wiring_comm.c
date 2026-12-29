#include "wiring_stategrid.h"

#include <string.h>

#include "targets/metering/stategrid_single/app/uart_timeout.h"
#include "cpu_surport.h"
#include "targets/metering/stategrid_single/app/pids.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
static __attribute__((noinline)) void publish_event(stategrid_context_t *instance,
                                                    nd_event_topic_t topic,
                                                    uint8_t on, int power)
{
    nd_event_t event;

    event.topic = topic;
    event.timestamp_ms = instance->ms;
    event.data.alarm.mask = 0;
    if (power) {
        event.data.power.on = on;
    }
    nd_bus_publish(stategrid_board_root()->app.bus, &event);
}

void stategrid_comm_publish_event(stategrid_context_t *instance, nd_event_topic_t topic)
{
    publish_event(instance, topic, 0, 0);
}

void stategrid_comm_publish_power_event(stategrid_context_t *instance, uint8_t on)
{
    publish_event(instance, ND_EVENT_POWER_CHANGE, on, 1);
}

int stategrid_wiring_comm_buffers(stategrid_context_t *ctx)
{
    stategrid_context_t *instance = ctx;
    (void)instance;
    uint8_t* buf = nd_malloc(instance, control_block_cache, 4);
    if (buf == NULL)
    {
        return -1;
    }
    fifoBuf_init(&ctx->pipe_rtc, buf, 4);

    buf = nd_malloc(instance, control_block_cache, 8);
    if (buf == NULL)
    {
        return -1;
    }
    fifoBuf_init(&ctx->pipe_key, buf, 8);

    ctx->apdu_cache = nd_malloc(instance, control_block_cache, STG_698_APDU_CACHE_SIZE);
    if (ctx->apdu_cache == NULL)
    {
        return -1;
    }
    return 0;
}

int stategrid_wiring_comm_698_block(stategrid_context_t *ctx)
{
    stategrid_context_t *instance = ctx;
    /* One scratch, one frame buffer and one APDU work area serve all 698
     * links; the poll call is serial and the work-area owner serializes any
     * transaction that outlives one poll pass. */
    {
        static const uint16_t sizes[3] = {
            STG_698_SCRATCH_SIZE, STG_698_TX_SIZE,
            sizeof(nd698_apdu_work_t),
        };
        uint8_t *p[3];
        for (uint8_t i = 0; i < 3; i++) {
            p[i] = nd_malloc(instance, control_block_698_name, sizes[i]);
        }
        ctx->dl698_scratch = p[0];
        ctx->dl698_tx = p[1];
        ctx->dl698_work = (nd698_apdu_work_t *)p[2];
        if ((p[0] == NULL) || (p[1] == NULL) || (p[2] == NULL))
        {
            return -1;
        }
    }
    memset(ctx->dl698_work, 0, sizeof(*ctx->dl698_work));
    uint8_t *bufs[2];
    for (uint8_t i = 0; i < 2; i++) {
        bufs[i] = nd_malloc(instance, control_block_698_name,
                            STG_698_WORK_BUFFER_SIZE);
    }
    ctx->dl698_work->apdu = bufs[0];
    ctx->dl698_work->apdu_cap = bufs[0] == NULL ? 0 : STG_698_WORK_BUFFER_SIZE;
    ctx->dl698_work->response = bufs[1];
    ctx->dl698_work->response_cap = bufs[1] == NULL ? 0 : STG_698_WORK_BUFFER_SIZE;
    if ((bufs[0] == NULL) || (bufs[1] == NULL))
    {
        return -1;
    }
    return 0;
}

int stategrid_wiring_comm_645_block(stategrid_context_t *ctx)
{
    (void)ctx;
    return 0;
}

int stategrid_wiring_comm_bus(stategrid_context_t *ctx)
{
    stategrid_context_t *instance = ctx;
    (void)instance;
    stategrid_board_state_t *board = stategrid_board_root();
    board->app.bus = nd_bus_init(&board->app.bus_storage);
    if (board->app.bus == NULL)
    {
        return -1;
    }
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

    if (fifoBuf_getUsed(&context->pipe_uart[index]) > 0) {
        uint8_t byte = (uint8_t)fifoBuf_getByte(&context->pipe_uart[index]);

        if (IRQ_UART_RX_TM_OUT == byte) {
            return 1;
        }
    }
    return 0;
}
