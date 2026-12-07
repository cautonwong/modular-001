#include "smoke.h"

#include "soc_port.h"

volatile uint32_t hfp_smoke_status
    __attribute__((section(".smoke"), used));

void app_smoke(void)
{
    uint32_t start = soc_lptim_raw();

    soc_clock_smoke();
    soc_dma_smoke();
    (void)soc_lvd_triggered();
    soc_wdt_start();
    for (uint32_t guard = 0; guard < 200000u; guard++) {
        if (soc_lptim_raw() != start) {
            hfp_smoke_status |= 1u;      /* LPTIM monotonic */
            break;
        }
    }
    soc_wdt_kick();
    hfp_smoke_status |= 2u;              /* watchdog kick */
}
