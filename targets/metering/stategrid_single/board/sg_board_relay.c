#include <stdbool.h>
#include <stdint.h>

#include "infra/soc/v85xxp/v8500/nd_v8500_relay.h"
#include "targets/metering/stategrid_single/board/relay_config.h"
#include "targets/metering/stategrid_single/board/time_link_instance.h"

uint8_t Magnetic_hold_relay_Init(void)
{
    return nd_v8500_relay_init(&ndv_time_link_instance);
}

uint8_t Magnetic_hold_relay_connect(void)
{
    return nd_v8500_relay_connect(&ndv_time_link_instance);
}

uint8_t Magnetic_hold_relay_disconnect(void)
{
    return nd_v8500_relay_disconnect(&ndv_time_link_instance);
}
