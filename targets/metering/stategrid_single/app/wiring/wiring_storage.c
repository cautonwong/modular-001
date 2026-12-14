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
    stategrid_context_t *instance = ctx;
    (void)instance;
    ///////////////////////////////申请一个cache的BLOCK = 02/////////////////////////////////////////////
    if (NULL == add_block(instance, RES_DEV_RAM, control_block_cache,
                          STG_RAM_CACHE_BLOCK_SIZE))
    {
        return -1;
    }
    return 0;
}

int stategrid_wiring_storage_resources(stategrid_context_t *ctx)
{
    stategrid_context_t *instance = ctx;
    //注册EPROM
    if (1 != add_device(instance, RES_DEV_EEPROM, 0x00))
    {
        return -1;
    }
    //注册FLASH
    if (1 != add_device(instance, RES_DEV_FLASH, BOARD_FLASH_SECTOR))
    {
        return -1;
    }


    //注册参数区1 及其备份区
    if (NULL == register_parameter(instance, RES_DEV_EEPROM, mbase_block_parameter_1, 1 * 1024, (resource_supply_fn)supply_parameter_1_info))
    {
        return -1;
    }
    if (NULL == register_parameter(instance, RES_DEV_EEPROM, mbase_block_parameter_1_bp, 1 * 1024, (resource_supply_fn)supply_parameter_1_info))
    {
        return -1;
    }

    //注册事件的管理区/参数区
    if (NULL == register_parameter(instance, RES_DEV_EEPROM, mbase_block_parameter, 15 * 1024, (resource_supply_fn)supply_parameter_info))
    {
        return -1;
    }


    //申请一块参数保存区的EPROM区域 及备份区
    if (NULL == add_block(instance, RES_DEV_EEPROM, mbase_block_static_eprom, STG_RAM_MBASE_STATIC_SIZE))//主区
    {
        return -1;
    }
    if (NULL == add_block(instance, RES_DEV_EEPROM, mbase_block_static_eprom_bp, STG_RAM_MBASE_STATIC_SIZE))//备份
    {
        return -1;
    }

    //申请一块掉电保存的EPROM区域
    if (NULL == add_block(instance, RES_DEV_EEPROM, mbase_block_persistent_eprom, STG_RAM_MBASE_PERSISTENT_SIZE))
    {
        return -1;
    }


    //注册事件
    if (NULL == register_log(instance, RES_DEV_EEPROM, mbase_block_event, RES_DEV_EEPROM, mbase_block_parameter, 26 * 1024, (resource_supply_fn)supply_event_info))
    {
        return -1;
    }

    /* Bind the energy snapshot after every EEPROM block is registered. The
     * guard reads the allocator high water mark, so a future add_block that
     * crosses 0xC000 fails boot instead of silently sharing the region. The
     * legacy record offset is also pinned: adoption reads exactly the bytes
     * the old firmware wrote. */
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

    //注册冻结1-flash
    //必须为flash 首个块，和升级文件缓存 共用
    if (NULL == register_log(instance, RES_DEV_FLASH, mbase_block_event_flash1, RES_DEV_EEPROM, mbase_block_parameter, (MinuteFreeze_SECTION_SIZE) * 4 * 1024, (resource_supply_fn)supply_event_flash_1_info))
    {
        return -1;
    }

    //注册一个698的MAP
    if (NULL == register_map(instance, res_map_698,
                             (resource_map_fn)nd_sg698_resource))
    {
        return -1;
    }

    //注册冻结2-flash
    if (NULL == register_log(instance, RES_DEV_FLASH, mbase_block_event_flash2, RES_DEV_EEPROM, mbase_block_parameter, (HourFreeze_SECTION_SIZE + DayFreeze_SECTION_SIZE + MonthFreeze_SECTION_SIZE) * 4 * 1024, (resource_supply_fn)supply_event_flash_2_info))
    {
        return -1;
    }
    //申请一块-flash
    if (NULL == add_block(instance, RES_DEV_FLASH, public_block_flash, 4096*2))
    {
        return -1;
    }
    /* Re-check after the last registration: a future EEPROM allocation added
     * below this point must not silently land on the snapshot region. */
    if (!energy_region_free(instance, NULL))
    {
        return -1;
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
