#include "wiring_stategrid.h"

#include "targets/metering/stategrid_single/app/metering_energy_adapter.h"

/* Converted from the infra driver port; the engine port type stays
 * component-owned and the infra driver never includes it. */

static int energy_region_free(stategrid_context_t *instance, uint32_t *out_used)
{
    uint32_t eeprom_used = 0;

    if (get_device_used(instance, RES_DEV_EEPROM, &eeprom_used) != 1
        || eeprom_used >= STG_ENERGY_SNAPSHOT_OFFSET)
    {
        return 0;
    }
    if (out_used != NULL)
    {
        *out_used = eeprom_used;
    }
    return 1;
}

int stategrid_wiring_storage_cache(stategrid_context_t *ctx)
{
    (void)ctx;
    return 0;
}

int stategrid_wiring_storage_resources(stategrid_context_t *ctx)
{
    stategrid_context_t *instance = ctx;
    /* Bind the energy snapshot after the compile-time block table fixes the
     * EEPROM high water mark below 0xC000 and keeps the legacy record offset
     * at 0x450D. */
    {
        uint32_t eeprom_used = 0;
        uint32_t persistent_addr = 0;
        nd_pulse_snapshot_config_t energy_config;

        if (!energy_region_free(instance, &eeprom_used)
            || get_block_frist_addr(instance, RES_DEV_EEPROM,
                                    mbase_block_persistent_eprom,
                                    &persistent_addr) != 1
            || persistent_addr + 3u != STG_ENERGY_LEGACY_RECORD_OFFSET)
        {
            return -1;
        }
        nd_eeprom_block_init(&ctx->energy_block, board_eeprom(ctx->board),
                             BOARD_EEPROM_SIZE);
        nd_driver_block_ops_t *eeprom = nd_eeprom_block_port(&ctx->energy_block);
        if (eeprom == NULL)
        {
            return -1;
        }
        stategrid_board_root()->app.eeprom_ops = (nd_block_ops_t){
            .ctx = eeprom->ctx, .read = eeprom->read,
            .program = eeprom->program, .erase = eeprom->erase,
            .size = eeprom->size, .erase_unit = eeprom->erase_unit,
        };
        energy_config.block = &stategrid_board_root()->app.eeprom_ops;
        energy_config.offset = STG_ENERGY_SNAPSHOT_OFFSET;
        energy_config.blob_bytes = STG_ENERGY_SNAPSHOT_BLOB_BYTES;
        if (nd_pulse_snapshot_init(&ctx->energy_store_storage,
                                   &energy_config) != 0)
        {
            return -1;
        }
        ctx->energy_store = nd_pulse_snapshot_port(&ctx->energy_store_storage);
        ctx->legacy_energy_offset = persistent_addr + 3u;
        ctx->legacy_energy_flag_offset =
            persistent_addr + legacy_energy_ec_offset();
        ctx->legacy_energy_ec2_energy_index =
            ((uint32_t)RES_DEV_EEPROM << 24)
            + ((uint32_t)mbase_block_parameter_1 << 16) + Energy_block;
        ctx->legacy_energy_ec2_month_index =
            ((uint32_t)RES_DEV_EEPROM << 24)
            + ((uint32_t)mbase_block_parameter_1 << 16) + UseEnergy_block;
        /* Bind the singleton ledger once, before any read path can build a
         * handle from mbase alone and miss the store. */
        (void)metering_energy_ledger_from_instance(ctx);
#ifdef ND_FIRMWARE_SIM
        nd_sim_storage_layout(eeprom_used, STG_ENERGY_SNAPSHOT_OFFSET);
#endif
    }

    return 0;
}

int stategrid_wiring_storage_restore(stategrid_context_t *ctx)
{
    stategrid_context_t *instance = ctx;
    void *port = stategrid_resource_port(instance);
    uint32_t addr = 0;
    get_block_frist_addr(instance, RES_DEV_RAM, mbase_block_static, &addr);//RAM对应的地址
    uint32_t res = get_res(RES_DEV_EEPROM, mbase_block_static_eprom);
    nd_get_block(instance, res, (uint8_t*)addr, STG_RAM_MBASE_STATIC_SIZE); //将EPROM中的数据恢复到RAM;

    //复位次数
    uint32_t count = 0;
    addr = ((RES_DEV_EEPROM << 24) + (mbase_block_parameter << 16) + ResetCount);
    nd_get_index_port(port, addr, (uint8_t*)&count, sizeof(count));
    count++;
    nd_set_index_port(port, addr, (uint8_t*)&count, sizeof(count));

    /* Load the energy base before the loop starts: a clear or a 645 command
     * that arrives in the first second must see a restored book. A failed
     * read stays pending and the 1 Hz service retries it. */
    (void)metering_energy_service(ctx);
    return 0;
}
