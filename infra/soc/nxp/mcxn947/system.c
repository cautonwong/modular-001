#include "soc.h"

void nd_mcxn947_system_init(void)
{
    nd_mcxn947_clock_init();
    nd_mcxn947_power_gate(ND_MCXN947_POWER_SRAM0, 1);
    nd_mcxn947_power_gate(ND_MCXN947_POWER_SRAM1, 1);
    nd_mcxn947_mpu_setup();
    nd_mcxn947_lptim_start();
    nd_mcxn947_lvd_enable(2u);
}
