#include "soc.h"

static volatile uint32_t *reg32(uint32_t base, uint32_t offset)
{
    return (volatile uint32_t *)(uintptr_t)(base + offset);
}

static void wait_set(volatile uint32_t *reg, uint32_t mask)
{
    /* Bounded: a missing clock in a smoke simulator must not hang forever. */
    for (uint32_t guard = 0; guard < 1000000u; guard++) {
        if ((*reg & mask) != 0u) {
            return;
        }
    }
}

void nd_stm32u5_clock_init(void)
{
    volatile uint32_t *cr = reg32(ND_STM32U5_RCC_BASE, 0x00u);
    volatile uint32_t *cfgr1 = reg32(ND_STM32U5_RCC_BASE, 0x1Cu);

    *cr |= ND_STM32U5_RCC_CR_MSISON;
    wait_set(cr, ND_STM32U5_RCC_CR_MSISRDY);
    *cfgr1 = ND_STM32U5_RCC_CFGR1_SW_MSIS;
    *cr &= ~ND_STM32U5_RCC_CR_PLL1ON;
}

int nd_stm32u5_clock_set_profile(nd_stm32u5_clock_profile_t profile)
{
    volatile uint32_t *cr = reg32(ND_STM32U5_RCC_BASE, 0x00u);
    volatile uint32_t *cfgr1 = reg32(ND_STM32U5_RCC_BASE, 0x1Cu);

    if (profile == ND_STM32U5_CLOCK_RUN_HF) {
        *cr |= ND_STM32U5_RCC_CR_PLL1ON;
        wait_set(cr, ND_STM32U5_RCC_CR_PLL1RDY);
        *cfgr1 = ND_STM32U5_RCC_CFGR1_SW_PLL1;
        return 0;
    }
    *cfgr1 = ND_STM32U5_RCC_CFGR1_SW_MSIS;
    *cr &= ~ND_STM32U5_RCC_CR_PLL1ON;
    return 0;
}
