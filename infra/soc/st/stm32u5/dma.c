#include "soc.h"

static volatile uint32_t *reg32(uint32_t base, uint32_t offset)
{
    return (volatile uint32_t *)(uintptr_t)(base + offset);
}

/* One-shot GPDMA1 channel 0 memory copy. The smoke image uses it to prove the
 * channel clock, base registers and enable bit reachable; a product board
 * replaces this with its own non-blocking transfer state machine. */
void nd_stm32u5_dma_copy(volatile void *dst, const volatile void *src,
                         uint32_t bytes)
{
    volatile uint32_t *cbr1 = reg32(ND_STM32U5_GPDMA1_CH0_BASE, 0x00u);
    volatile uint32_t *csar = reg32(ND_STM32U5_GPDMA1_CH0_BASE, 0x04u);
    volatile uint32_t *cdar = reg32(ND_STM32U5_GPDMA1_CH0_BASE, 0x08u);
    volatile uint32_t *ctr1 = reg32(ND_STM32U5_GPDMA1_CH0_BASE, 0x0Cu);
    volatile uint32_t *ccr = reg32(ND_STM32U5_GPDMA1_CH0_BASE, 0x20u);

    *cbr1 = 0u;
    *csar = (uint32_t)(uintptr_t)src;
    *cdar = (uint32_t)(uintptr_t)dst;
    *ctr1 = bytes & 0xFFFFu;
    *ccr = 1u;                                /* channel enable */
    for (uint32_t guard = 0; guard < 1000000u; guard++) {
        if ((*ccr & 1u) == 0u) {
            return;
        }
    }
}
