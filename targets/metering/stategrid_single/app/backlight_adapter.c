#include "targets/metering/stategrid_single/app/display/backlight.h"
#include "targets/metering/stategrid_single/board/board_io.h"
#include <stddef.h>
#include "targets/metering/stategrid_single/app/stategrid_context.h"

void nd_backlight_set(void *ctx, int on)
{
    (void)ctx;
    nd_board_backlight_set(on);
}
