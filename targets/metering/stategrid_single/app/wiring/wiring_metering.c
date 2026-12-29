#include "wiring_stategrid.h"

#include "domains/metering/metering_input.h"
#include "targets/metering/stategrid_single/board/meter_config.h"
#include "cpu_surport.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
int stategrid_wiring_metering_mbase(stategrid_context_t *ctx)
{
    uint32_t mbase_addr = 0;
    if (1 != get_block_frist_addr(ctx, RES_DEV_RAM, mbase_control_block_name, &mbase_addr))
    {
        return -1;
    }
    stategrid_context_set_mbase(ctx, (struct mbase_control_block_t *)mbase_addr);
    return 0;
}

int stategrid_wiring_metering_regions(stategrid_context_t *ctx)
{
    static const uint8_t names[3] = {
        mbase_block_static, mbase_block_cache, mbase_block_persistent
    };
    static const uint32_t sizes[3] = {
        STG_RAM_MBASE_STATIC_SIZE, STG_RAM_MBASE_CACHE_SIZE,
        STG_RAM_MBASE_PERSISTENT_SIZE
    };
    for (uint8_t i = 0; i < 3; i++) {
        uint32_t addr = 0;
        if (1 != get_block_frist_addr(ctx, RES_DEV_RAM, names[i], &addr))
        {
            return -1;
        }
        memset((uint8_t *)(uintptr_t)addr, 0x00, sizes[i]);
    }
    return 0;
}

int stategrid_wiring_metering_apps(stategrid_context_t *ctx)
{
    stategrid_context_t *instance = ctx;
    (void)instance;
    /* Demand and relay load control use instance storage; no heap. */
    ctx->demand = nd_demand_adapter_init(
        &ctx->demand_storage, &nd_mbase_active_power(ctx->mbase));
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

int nd_metering_input_read(void *ctx, nd_metering_input_t input,
                           int32_t *value)
{
    static const uint8_t channels[] = {
        ND_ADC_CHANNEL_TEMPERATURE, ND_ADC_CHANNEL_BATTERY
    };
    uint8_t channel;

    (void)ctx;
    if ((unsigned int)input > ND_METERING_INPUT_BATTERY) {
        return 0;
    }
    channel = channels[input];
    if (!mcu_adc_start_once(channel))
    {
        return 0;
    }
    return read_mcu_adc_measure_value(channel, value) != 0;
}
