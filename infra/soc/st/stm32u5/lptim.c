#include "soc.h"

static volatile uint32_t *reg32(uint32_t base, uint32_t offset)
{
    return (volatile uint32_t *)(uintptr_t)(base + offset);
}

void nd_stm32u5_lptim_start(void)
{
    volatile uint32_t *apb3enr = reg32(ND_STM32U5_RCC_BASE, 0xA8u);
    volatile uint32_t *cfgr = reg32(ND_STM32U5_LPTIM1_BASE, 0x0Cu);
    volatile uint32_t *arr = reg32(ND_STM32U5_LPTIM1_BASE, 0x18u);
    volatile uint32_t *cr = reg32(ND_STM32U5_LPTIM1_BASE, 0x10u);

    *apb3enr |= ND_STM32U5_RCC_APB3ENR_LPTIM1EN;
    /* LSE clock source, /2 prescaler: one count per 61 us. */
    *cfgr = ND_STM32U5_LPTIM_CFGR_CKSEL | ND_STM32U5_LPTIM_CFGR_PRESC_1;
    *arr = 0xFFFFu;
    *cr = ND_STM32U5_LPTIM_CR_ENABLE | ND_STM32U5_LPTIM_CR_CNTSTRT;
}

uint32_t nd_stm32u5_lptim_raw(void)
{
    return *reg32(ND_STM32U5_LPTIM1_BASE, 0x1Cu) & 0xFFFFu;
}

int nd_stm32u5_lptim_is_lse(void)
{
    /* RCC BDCR LSERDY: the crystal is the source only when it is healthy. */
    return (*reg32(ND_STM32U5_RCC_BASE, 0xF0u) & (1u << 1)) != 0u ? 1 : 0;
}
