#include "wiring_stategrid.h"

#include "domains/metering/metering_input.h"
#include "targets/metering/stategrid_single/board/meter_config.h"
#include "cpu_surport.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
_Static_assert(nd_mbase_offset_cache_section_start() == 0u,
               "mbase cache section must start at offset 0");
_Static_assert(nd_mbase_offset_static_section_start() == STG_RAM_MBASE_CACHE_SIZE,
               "mbase static section must follow cache section");
_Static_assert(nd_mbase_offset_persistent_section_start()
                   == STG_RAM_MBASE_CACHE_SIZE + STG_RAM_MBASE_STATIC_SIZE,
               "mbase persistent section must follow static section");

int stategrid_wiring_metering_mbase(stategrid_context_t *ctx)
{
    stategrid_context_set_mbase(
        ctx, (struct mbase_control_block_t *)(void *)((uint8_t *)ctx + STG_RAM_OFF_MBASE));
    return 0;
}

int stategrid_wiring_metering_regions(stategrid_context_t *ctx)
{
#ifndef __arm__
    memset(ctx->mbase, 0x00, STG_RAM_MBASE_USED);
#else
    (void)ctx;
#endif
    return 0;
}

int stategrid_wiring_metering_apps(stategrid_context_t *ctx)
{
    stategrid_context_t *instance = ctx;
    (void)instance;
    /* Demand and relay load control use instance storage; no heap. */
    ctx->demand = nd_demand_adapter_init(
        &ctx->demand_storage, &nd_mbase_active_power(ctx->mbase));
#ifndef __arm__
    if (ctx->demand == NULL)
    {
        return -1;
    }
#endif

#ifdef __arm__
    *((uint8_t *)(void *)&ctx->relay_control_storage) = 1u;
#else
    ctx->relay_control = load_control_init(&ctx->relay_control_storage);
    if (ctx->relay_control == NULL)
    {
        return -1;
    }
#endif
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
