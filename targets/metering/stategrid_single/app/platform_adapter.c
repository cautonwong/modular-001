
#include "infra/soc/v85xxp/v8500/v85xxp_system.h"
#include "targets/metering/stategrid_single/board/board_io.h"
#include "targets/metering/stategrid_single/board/board_eeprom.h"
#include "targets/metering/stategrid_single/app/metering_energy_adapter.h"

#include "components/core/ports/platform.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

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
