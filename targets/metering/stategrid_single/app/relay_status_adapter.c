#include "domains/power_control/load_control/relay_status.h"
#include "targets/metering/stategrid_single/board/board_io.h"
#include <stddef.h>
#include "targets/metering/stategrid_single/app/stategrid_context.h"

int nd_relay_status_is_off(void *ctx)
{
    (void)ctx;
    return nd_board_relay_is_off();
}
