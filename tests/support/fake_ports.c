/* Link-time fakes for the cardinality-1 consumer ports. Weak so a test that
 * needs different behavior can define the same symbol strongly. */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "components/core/ports/platform.h"
#include "components/core/ports/record_storage.h"
#include "components/core/ports/resource_access.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "domains/common/timer.h"
#include "domains/power_control/load_control/relay_status.h"
#include "domains/metering/metering_input.h"
#include "targets/metering/stategrid_single/app/display/backlight.h"

#define WEAK __attribute__((weak))

WEAK int16_t nd_get_index_port(void *ctx, uint32_t index, uint8_t *buf,
                               uint16_t size)
{
    (void)ctx;
    (void)index;
    (void)buf;
    (void)size;
    return 0;
}

WEAK int16_t nd_set_index_port(void *ctx, uint32_t index, uint8_t *buf,
                               uint16_t size)
{
    (void)ctx;
    (void)index;
    (void)buf;
    (void)size;
    return 0;
}

WEAK int16_t nd_get_offset_port(void *ctx, uint32_t offset, uint8_t *buf,
                                uint16_t len)
{
    (void)ctx;
    (void)offset;
    (void)buf;
    (void)len;
    return 0;
}

WEAK int16_t nd_set_offset_port(void *ctx, uint32_t offset, uint8_t *buf,
                                uint16_t len)
{
    (void)ctx;
    (void)offset;
    (void)buf;
    (void)len;
    return 0;
}

WEAK int16_t nd_get_index_e2p_port(void *ctx, uint8_t *buf,
                                   uint8_t block_name, uint16_t id,
                                   uint16_t len)
{
    (void)ctx;
    (void)buf;
    (void)block_name;
    (void)id;
    (void)len;
    return 0;
}

WEAK int16_t nd_set_index_e2p_port(void *ctx, uint8_t *buf,
                                   uint8_t block_name, uint16_t id,
                                   uint16_t len)
{
    (void)ctx;
    (void)buf;
    (void)block_name;
    (void)id;
    (void)len;
    return 0;
}

WEAK int16_t sg_param_read(void *ctx, uint16_t param_id, void *buf,
                            uint16_t len)
{
    int16_t rc = nd_get_index_port(ctx, get_res(DEV_EEPROM, mbase_block_parameter)
                                   + param_id, (uint8_t *)buf, len);
    if (rc < 0 && buf != NULL && len > 0u) memset(buf, 0, len);
    return rc;
}

WEAK int16_t sg_param_write(void *ctx, uint16_t param_id, const void *buf,
                            uint16_t len)
{
    return nd_set_index_port(ctx, get_res(DEV_EEPROM, mbase_block_parameter)
                             + param_id, (uint8_t *)(uintptr_t)buf, len);
}

WEAK int16_t sg_param1_io(void *ctx, uint16_t param_id, void *buf,
                          uint16_t len, uint8_t is_write)
{
    uint32_t index = get_res(DEV_EEPROM, mbase_block_parameter_1) + param_id;
    return is_write
        ? nd_set_index_port(ctx, index, (uint8_t *)buf, len)
        : nd_get_index_port(ctx, index, (uint8_t *)buf, len);
}

WEAK int16_t sg_ee_region_io(void *ctx, uint8_t region, uint16_t off,
                             void *buf, uint16_t len, uint8_t is_write)
{
    static const uint8_t k_block[3] = {
        mbase_block_static_eprom, mbase_block_static_eprom_bp,
        mbase_block_persistent_eprom,
    };
    if (region > 2u) return -1;
    uint32_t index = get_res(DEV_EEPROM, k_block[region]) + off;
    return is_write
        ? nd_set_offset_port(ctx, index, (uint8_t *)buf, len)
        : nd_get_offset_port(ctx, index, (uint8_t *)buf, len);
}

WEAK int16_t nd_get_offset_flash_port(void *ctx, uint8_t blockname,
                                      uint32_t addr_offset, uint8_t *buf,
                                      uint16_t len)
{
    (void)ctx;
    (void)blockname;
    (void)addr_offset;
    (void)buf;
    (void)len;
    return 0;
}

WEAK int16_t nd_set_offset_flash_port(void *ctx, uint8_t blockname,
                                      uint32_t addr_offset, uint8_t *buf,
                                      uint16_t len, uint8_t check_erase)
{
    (void)ctx;
    (void)blockname;
    (void)addr_offset;
    (void)buf;
    (void)len;
    (void)check_erase;
    return 0;
}

WEAK int16_t nd_log_output_port(void *ctx, uint32_t index, uint8_t *buf,
                                uint16_t buf_size,
                                struct circular_info_t *info)
{
    (void)ctx;
    (void)index;
    (void)buf;
    (void)buf_size;
    (void)info;
    return 0;
}

WEAK int nd_log_clean_port(void *ctx, uint32_t index)
{
    (void)ctx;
    (void)index;
    return 0;
}

WEAK int16_t nd_log_append_port(void *ctx, uint32_t index, uint8_t *buf,
                                uint16_t unit_size)
{
    (void)ctx;
    (void)index;
    (void)buf;
    (void)unit_size;
    return 0;
}

WEAK int16_t nd_log_append_revise_port(void *ctx, uint32_t index,
                                       uint8_t *buf, uint16_t offset,
                                       uint16_t unit_size)
{
    (void)ctx;
    (void)index;
    (void)buf;
    (void)offset;
    (void)unit_size;
    return 0;
}

WEAK void nd_platform_watchdog_kick(void *ctx)
{
    (void)ctx;
}

WEAK void nd_platform_event_output_set(void *ctx, bool enable)
{
    (void)ctx;
    (void)enable;
}

WEAK bool nd_platform_device_error(void *ctx)
{
    (void)ctx;
    return false;
}

WEAK void nd_platform_device_error_reported(void *ctx)
{
    (void)ctx;
}

WEAK int nd_record_storage_save_index(void *ctx, uint32_t oad,
                                      uint32_t *index)
{
    (void)ctx;
    (void)oad;
    (void)index;
    return 0;
}

WEAK int nd_record_storage_change_format(void *ctx, uint8_t *des,
                                         const uint8_t *src,
                                         uint32_t oad_req, uint32_t oad_src,
                                         int mode)
{
    (void)ctx;
    (void)des;
    (void)src;
    (void)oad_req;
    (void)oad_src;
    (void)mode;
    return 0;
}

WEAK int nd_record_storage_clear_program_list(void *ctx, void *pipeline,
                                              void *mesg)
{
    (void)ctx;
    (void)pipeline;
    (void)mesg;
    return 0;
}

WEAK int nd_record_storage_trigger_645_record(void *ctx, uint32_t di,
                                              uint8_t tag)
{
    (void)ctx;
    (void)di;
    (void)tag;
    return 0;
}

WEAK void nd_timer_start_one(void *ctx, uint8_t timer_id, uint32_t count)
{
    (void)ctx;
    (void)timer_id;
    (void)count;
}

WEAK int nd_relay_status_is_off(void *ctx)
{
    (void)ctx;
    return 0;
}

WEAK int nd_metering_input_read(void *ctx, nd_metering_input_t input,
                                int32_t *value)
{
    (void)ctx;
    (void)input;
    if (value != NULL) {
        *value = 0;
    }
    return 1;
}
