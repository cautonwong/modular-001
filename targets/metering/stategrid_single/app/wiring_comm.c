#include "wiring_stategrid.h"

void stategrid_comm_publish_event(stategrid_context_t *instance, nd_event_topic_t topic)
{
    nd_event_t event = { 0 };

    event.topic = topic;
    event.timestamp_ms = ((stategrid_context_t *)instance)->ms;
    nd_bus_publish(stategrid_board_root()->app.bus, &event);
}

void stategrid_comm_publish_power_event(stategrid_context_t *instance, uint8_t on)
{
    nd_event_t event = { 0 };

    event.topic = ND_EVENT_POWER_CHANGE;
    event.timestamp_ms = ((stategrid_context_t *)instance)->ms;
    event.data.power.on = on;
    nd_bus_publish(stategrid_board_root()->app.bus, &event);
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
    (void)instance;
    /////////////////////////////////////申请一个698应用的BLOCK = 03/////////////////////////////////////////////////
    if (NULL == add_block(instance, RES_DEV_RAM, control_block_698_name,
                          STG_698_BLOCK_SIZE))
    {
        return -1;
    }
    /* One scratch and one frame buffer serve all 698 links; the poll call is
     * serial, so no two engines use them at once. */
    ctx->dl698_scratch = nd_malloc(instance, control_block_698_name,
                                   STG_698_SCRATCH_SIZE);
    ctx->dl698_tx = nd_malloc(instance, control_block_698_name,
                              STG_698_TX_SIZE);
    if ((ctx->dl698_scratch == NULL) || (ctx->dl698_tx == NULL))
    {
        return -1;
    }
    return 0;
}

int stategrid_wiring_comm_645_block(stategrid_context_t *ctx)
{
    stategrid_context_t *instance = ctx;
    (void)instance;
    if (NULL == add_block(instance, RES_DEV_RAM, control_block_645,
                          STG_645_BLOCK_SIZE))
    {
        return -1;
    }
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
