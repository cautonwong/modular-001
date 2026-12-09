#include "hfp_rtos_app.h"

#include "targets/energy_control/rn8615_dualcore/board/board.h"

/* Poll cadence is the 100 Hz SysTimer period: 327 counts at 32.768 kHz. */
int main(void)
{
    board_init();
    app_init();
    for (;;) {
        uint32_t start;

        board_watchdog_kick();
        app_tick();
        (void)app_poll_once(app_core_instance());
        start = board_monotonic_ticks();
        while ((uint32_t)(board_monotonic_ticks() - start) < BOARD_TICK_TICKS) {
        }
    }
}
