#include <string.h>
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/core/ports/resource_access.h"
#include "components/core/types/type_def.h"
#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "domains/metering/run_status.h"
#include "components/protocol/dl698/nd698_types.h"
#include "domains/power_control/load_control/relay_status.h"
#include "targets/metering/stategrid_single/board/board_io.h"
#include "targets/metering/stategrid_single/app/events/events_applications.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "components/core/ports/platform.h"
#include "components/core/utils/utils.h"

#include "components/profiles/stategrid_single/persistence/legacy_energy_codec.h"
#include "infra/soc/v85xxp/v8500/v85xxp_system.h"
#include "targets/metering/stategrid_single/board/board_eeprom.h"
#include "targets/metering/stategrid_single/app/metering_energy_adapter.h"
void Meter_Run_State(void *instance, void *pipeline)
{
    struct mbase_control_block_t* mbase_cb;
    nd_run_status_inputs_t inputs;

    mbase_cb = ((stategrid_context_t *)instance)->mbase;

    inputs.battery_mv = nd_mbase_voltage_battery(mbase_cb);
    inputs.power_direction = nd_mbase_power_dir(mbase_cb);
    inputs.switch_error = nd_mbase_SwitchErrS_status(mbase_cb) == 1;
    inputs.esam_error = nd_mbase_esam_chip_abnormal(mbase_cb) == ND_WIRE_STATUS_SET;
    inputs.memory_error = nd_platform_device_error(instance);
    inputs.rtc_error = nd_mbase_RTCErrS_status(mbase_cb) == 1;
    inputs.over_current = get_activeflag(instance, OverCurrentAS);
    inputs.infrared_authenticated = nd_mbase_infrared_auth_timeout(mbase_cb) > 0;
    inputs.terminal_authenticated = nd_mbase_term_auth_timeout(mbase_cb) > 0;
    inputs.terminal_security = stategrid_698_connect_status(instance, 1) == true;
    inputs.master_security =
        stategrid_698_connect_status(instance, 0) == true ||
        nd_mbase_auth_timeout_645(mbase_cb) != 0;
    inputs.relay_alarm = (uint8_t)(nd_mbase_sta(mbase_cb) & F_RemoteAlarm);
    inputs.relay_commanded_off = (uint8_t)(nd_mbase_sta(mbase_cb) & REMOTE_CMD_REALAY_OFF_STA);
    inputs.protected_supply = (uint8_t)(nd_mbase_sta(mbase_cb) & 0x01);
    inputs.relay_off =
        (uint8_t)nd_relay_status_is_off(stategrid_relay_status_port(instance));
    inputs.cover_open = get_activeflag(instance, CoverOpenS);
    inputs.power_off = get_activeflag(instance, PowerOffS);

    nd_run_status_update(&inputs, nd_mbase_run_state(mbase_cb));
}

//static 参数校验
int16_t Check_para_Pro(void *instance)
{
    struct mbase_control_block_t* mbase_cb;
    uint32_t check_sum;
    uint32_t addr;
    size_t mbase_block_static_size = nd_mbase_offset_static_section_end() - nd_mbase_offset_static_section_start() + 1;

    mbase_cb = ((stategrid_context_t *)instance)->mbase;

    /******************* mbase_control_block_t *******************/
    check_sum = do_block_static_checksum(instance);
    if (nd_mbase_static_chksum(mbase_cb) == check_sum)
    {
        return 1;
    }

    get_block_frist_addr(instance, RES_DEV_RAM, mbase_block_static, &addr);
    nd_get_block(instance, get_res(DEV_EEPROM, mbase_block_static_eprom),
                 (uint8_t *)(uintptr_t)addr, mbase_block_static_size);
    check_sum = do_block_static_checksum(instance);
    int main_ok = nd_mbase_static_chksum(mbase_cb) == check_sum;

    nd_get_block(instance, get_res(DEV_EEPROM, mbase_block_static_eprom_bp),
                 (uint8_t *)(uintptr_t)addr, mbase_block_static_size);
    check_sum = do_block_static_checksum(instance);
    int backup_ok = nd_mbase_static_chksum(mbase_cb) == check_sum;

    if (main_ok)
    {
        if (backup_ok)
        {
            return 1;
        }
        nd_get_block(instance, get_res(DEV_EEPROM, mbase_block_static_eprom),
                     (uint8_t *)(uintptr_t)addr, mbase_block_static_size);
        nd_set_block(instance, get_res(DEV_EEPROM, mbase_block_static_eprom_bp),
                     (uint8_t *)(uintptr_t)addr, mbase_block_static_size);
        return 0;
    }
    if (backup_ok)
    {
        nd_set_block(instance, get_res(DEV_EEPROM, mbase_block_static_eprom),
                     (uint8_t *)(uintptr_t)addr, mbase_block_static_size);
        return 0;
    }
    return -1;
}

int nd_relay_status_is_off(void *ctx)
{
    (void)ctx;
    return nd_board_relay_is_off();
}

uint32_t do_checksum(uint8_t *buf, uint16_t len)
{
    return legacy_energy_checksum(buf, len);
}

uint32_t do_block_static_checksum(void *instance)
{
    uint8_t *buff;
    uint16_t len;
    struct mbase_control_block_t* mbase_cb;

    mbase_cb = ((stategrid_context_t *)instance)->mbase;

    buff = (uint8_t *)mbase_cb + nd_mbase_offset_static_section_start() + 1;

    len = (uint16_t)(nd_mbase_offset_static_chksum()
                     - nd_mbase_offset_static_section_start() - 1);

    return do_checksum(buff, len);
}

void nd_platform_watchdog_kick(void *ctx)
{
    (void)ctx;
    v85xxp_clear_watchdog();
}

void nd_platform_event_output_set(void *ctx, bool enable)
{
    (void)ctx;

    if (enable)
    {
        nd_board_plc_event_set(1);
    }
    else
    {
        nd_board_plc_event_set(0);
    }
}

bool nd_platform_device_error(void *ctx)
{
    stategrid_context_t *instance = ctx;

    if (instance == NULL) {
        return false;
    }
    return nd_board_device_error(instance->board) != 0
        || instance->storage_fault != 0;
}

void nd_platform_device_error_reported(void *ctx)
{
    metering_energy_storage_fault_reported(ctx);
}
