#include "app_core.h"
#include "board/board.h"

int main(void)
{
    if (app_init() != 0) {
        for (;;) {
        }
    }
    /* No interrupt is enabled in this image, so wfi would never wake and the
     * armed 1 s watchdog would reset the core. app_tick kicks the watchdog. */
    for (;;) {
        app_tick();
        (void)app_poll_once();
    }
}
