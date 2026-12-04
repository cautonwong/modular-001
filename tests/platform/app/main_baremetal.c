#include "hfp_rtos_app.h"
#include "smoke.h"
#include "soc_port.h"

int main(void)
{
    app_smoke();
    app_init();
    for (;;) {
        app_tick();
        (void)app_poll_once(app_core_instance());
        if (app_core_active_mask(app_core_instance()) == 0u
            && app_core_rings_empty(app_core_instance())) {
            soc_low_power();
        }
        soc_wdt_kick();
    }
}
