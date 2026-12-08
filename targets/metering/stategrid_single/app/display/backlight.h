#ifndef ND_DISPLAY_BACKLIGHT_H
#define ND_DISPLAY_BACKLIGHT_H

/* Cardinality 1: the board backlight is linked directly. */
void nd_backlight_set(void *ctx, int on);

#endif
