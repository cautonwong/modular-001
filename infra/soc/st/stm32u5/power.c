#include "soc.h"

static volatile uint32_t *reg32(uint32_t base, uint32_t offset)
{
    return (volatile uint32_t *)(uintptr_t)(base + offset);
}

void nd_stm32u5_power_gate(nd_stm32u5_power_domain_t domain, int on)
{
    volatile uint32_t *cr2 = reg32(ND_STM32U5_PWR_BASE, 0x04u);
    volatile uint32_t *ahb1enr = reg32(ND_STM32U5_RCC_BASE, 0x88u);

    switch (domain) {
    case ND_STM32U5_POWER_SRAM1:
        if (on) {
            *cr2 &= ~ND_STM32U5_PWR_CR2_SRAM1PDS1;
        } else {
            *cr2 |= ND_STM32U5_PWR_CR2_SRAM1PDS1;
        }
        break;
    case ND_STM32U5_POWER_SRAM2:
        if (on) {
            *cr2 &= ~ND_STM32U5_PWR_CR2_SRAM2PDS1;
        } else {
            *cr2 |= ND_STM32U5_PWR_CR2_SRAM2PDS1;
        }
        break;
    case ND_STM32U5_POWER_GPDMA1:
        if (on) {
            *ahb1enr |= ND_STM32U5_RCC_AHB1ENR_GPDMA1EN;
        } else {
            *ahb1enr &= ~ND_STM32U5_RCC_AHB1ENR_GPDMA1EN;
        }
        break;
    default:
        break;
    }
}
