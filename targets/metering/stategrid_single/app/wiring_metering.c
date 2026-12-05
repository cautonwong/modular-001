#include "wiring_stategrid.h"

struct mbase_control_block_t *mbase_cb_do_not_operation;

int stategrid_wiring_metering_mbase(stategrid_context_t *ctx)
{
    stategrid_context_t *instance = ctx;
    (void)instance;
    ////////////////////////////申请一个mbase应用的BLOCK = 04/////////////////////////////////////////////
    if (NULL == add_block(instance, RES_DEV_RAM, mbase_control_block_name, STG_RAM_MBASE_BLOCK_SIZE))
    {
        return -1;
    }
    uint32_t mbase_addr = 0;
    if (1 != get_block_frist_addr(instance, RES_DEV_RAM, mbase_control_block_name, &mbase_addr))
    {
        return -1;
    }
    mbase_cb_do_not_operation = (struct mbase_control_block_t*)mbase_addr;
    stategrid_context_set_mbase(ctx, mbase_cb_do_not_operation);
    return 0;
}

int stategrid_wiring_metering_regions(stategrid_context_t *ctx)
{
    stategrid_context_t *instance = ctx;
    (void)instance;
    //mbase分三个区
    //mbase_block_static
    size_t mbase_block_static_size = STG_RAM_MBASE_STATIC_SIZE;
    struct resource_block_t* static_block = add_inside_block(instance, RES_DEV_RAM, mbase_control_block_name, mbase_block_static, mbase_block_static_size, 0x00);
    if (NULL == static_block)
    {
        return -1;
    }
    memset((uint8_t*)static_block->first_addr, 0x00, mbase_block_static_size);
    //mbase_block_cache
    size_t mbase_block_cache_size = STG_RAM_MBASE_CACHE_SIZE;
    struct resource_block_t* cache_block = add_inside_block(instance, RES_DEV_RAM, mbase_control_block_name, mbase_block_cache, mbase_block_cache_size, mbase_block_static_size);
    if (NULL == cache_block)
    {
        return -1;
    }
    memset((uint8_t*)cache_block->first_addr, 0x00, mbase_block_cache_size);
    //mbase_block_persistent
    size_t mbase_block_persistent_size = STG_RAM_MBASE_PERSISTENT_SIZE;
    struct resource_block_t* persistent_block = add_inside_block(instance, RES_DEV_RAM, mbase_control_block_name, mbase_block_persistent, mbase_block_persistent_size, mbase_block_static_size + mbase_block_cache_size);
    if (NULL == persistent_block)
    {
        return -1;
    }
    return 0;
}

int stategrid_wiring_metering_apps(stategrid_context_t *ctx)
{
    stategrid_context_t *instance = ctx;
    (void)instance;
    /* Demand and relay load control use instance storage; no heap. */
    ctx->demand = nd_demand_adapter_init(
        &ctx->demand_storage, &nd_mbase_active_power(nd_mb_mbase(instance)));
    if (ctx->demand == NULL)
    {
        return -1;
    }

    ctx->relay_control = load_control_init(&ctx->relay_control_storage);
    if (ctx->relay_control == NULL)
    {
        return -1;
    }
    return 0;
}
