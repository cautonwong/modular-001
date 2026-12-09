#include "soc.h"

static volatile uint32_t *reg32(uint32_t base, uint32_t offset)
{
    return (volatile uint32_t *)(uintptr_t)(base + offset);
}

void nd_stm32u5_wdt_start(uint32_t reload)
{
    volatile uint32_t *kr = reg32(ND_STM32U5_IWDG_BASE, 0x00u);
    volatile uint32_t *pr = reg32(ND_STM32U5_IWDG_BASE, 0x04u);
    volatile uint32_t *rlr = reg32(ND_STM32U5_IWDG_BASE, 0x08u);

    *kr = ND_STM32U5_IWDG_KEY_START;
    *kr = ND_STM32U5_IWDG_KEY_UNLOCK;
    *pr = 4u;                 /* LSI / 64 */
    *rlr = reload;
    *kr = ND_STM32U5_IWDG_KEY_RELOAD;
}

void nd_stm32u5_wdt_kick(void)
{
    *reg32(ND_STM32U5_IWDG_BASE, 0x00u) = ND_STM32U5_IWDG_KEY_RELOAD;
}
