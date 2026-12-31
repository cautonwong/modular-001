#ifndef ND_DISPLAY_BACKLIGHT_H
#define ND_DISPLAY_BACKLIGHT_H

#include "targets/metering/stategrid_single/board/board_io.h"

/* Cardinality 1: the board backlight is linked directly. */
static inline void nd_backlight_set(void *ctx, int on)
{
    (void)ctx;
    nd_board_backlight_set(on);
}

#endif
