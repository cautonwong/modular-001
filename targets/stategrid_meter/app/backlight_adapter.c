#include "targets/stategrid_meter/app/display/backlight.h"
#include "targets/stategrid_meter/board/board_io.h"
#include <stddef.h>
#include "targets/stategrid_meter/app/stategrid_context.h"

void nd_backlight_set(void *ctx, int on)
{
    (void)ctx;
    nd_board_backlight_set(on);
}


