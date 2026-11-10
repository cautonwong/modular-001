#include "targets/stategrid_meter/platform_adapter.h"

#include "nidavellir.h"
#include "infra/soc/v85xxp/v85xxp_system.h"
#include "infra/board/stategrid_meter/pin_function_def.h"

#include "application/ports/platform.h"

static void platform_watchdog_kick(void *ctx)
{
    (void)ctx;
    v85xxp_clear_watchdog();
}

static void platform_event_output_set(void *ctx, bool enable)
{
    (void)ctx;

    if (enable)
    {
        PLC_EVENOUT_EN();
    }
    else
    {
        PLC_EVENOUT_DIS();
    }
}

void stategrid_platform_bind(struct instance_t *instance)
{
    static nd_platform_port_t port;

    port.ctx = instance;
    port.watchdog_kick = platform_watchdog_kick;
    port.event_output_set = platform_event_output_set;
    nd_platform_bind(&port);
}
