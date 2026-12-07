#include "soc.h"

void nd_stm32u5_system_init(void)
{
    nd_stm32u5_clock_init();
    nd_stm32u5_power_gate(ND_STM32U5_POWER_SRAM1, 1);
    nd_stm32u5_power_gate(ND_STM32U5_POWER_SRAM2, 1);
    nd_stm32u5_power_gate(ND_STM32U5_POWER_GPDMA1, 1);
    nd_stm32u5_mpu_setup();
    nd_stm32u5_lptim_start();
    nd_stm32u5_lvd_enable(2u);
}
