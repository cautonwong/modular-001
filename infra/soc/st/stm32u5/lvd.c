#include "soc.h"

static volatile uint32_t *reg32(uint32_t base, uint32_t offset)
{
    return (volatile uint32_t *)(uintptr_t)(base + offset);
}

void nd_stm32u5_lvd_enable(unsigned level)
{
    volatile uint32_t *svmcr = reg32(ND_STM32U5_PWR_BASE, 0x10u);

    *svmcr = ND_STM32U5_PWR_SVMCR_LVDE | (level & 0x7u);
}

int nd_stm32u5_lvd_triggered(void)
{
    return (*reg32(ND_STM32U5_PWR_BASE, 0x3Cu)
            & ND_STM32U5_PWR_SVMSR_LVDOF) != 0u ? 1 : 0;
}
