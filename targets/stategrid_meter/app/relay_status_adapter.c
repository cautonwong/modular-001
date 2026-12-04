#include "domain/load_control/relay_status.h"
#include "targets/stategrid_meter/board/board_io.h"
#include <stddef.h>
#include "targets/stategrid_meter/app/stategrid_context.h"

int nd_relay_status_is_off(void *ctx)
{
    (void)ctx;
    return nd_board_relay_is_off();
}


