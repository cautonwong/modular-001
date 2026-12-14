#include "soc.h"

static volatile uint32_t *channel_reg(uint32_t offset)
{
    return (volatile uint32_t *)(uintptr_t)(ND_RNC406_GDMA0_BASE + offset);
}

/* One-shot GDMA0 channel 0 memory copy. The smoke image proves the channel
 * base and enable bit are reachable; a product replaces this with its own
 * non-blocking transfer state machine. */
void nd_rnc406_dma_copy(volatile void *dst, const volatile void *src,
                        uint32_t bytes)
{
    volatile uint32_t *ctrl = channel_reg(ND_RNC406_DMA_SXCTRL);
    volatile uint32_t *count = channel_reg(ND_RNC406_DMA_SXNDTR);
    volatile uint32_t *source = channel_reg(ND_RNC406_DMA_SXMADR);
    volatile uint32_t *dest = channel_reg(ND_RNC406_DMA_SXPADR);

    *ctrl = 0u;
    *count = bytes;
    *source = (uint32_t)(uintptr_t)src;
    *dest = (uint32_t)(uintptr_t)dst;
    *ctrl = ND_RNC406_DMA_CTRL_MSIZE_8 | ND_RNC406_DMA_CTRL_DIR
            | ND_RNC406_DMA_CTRL_EN;
    for (uint32_t guard = 0u; guard < 1000000u; guard++) {
        if ((*ctrl & ND_RNC406_DMA_CTRL_EN) == 0u) {
            return;
        }
    }
}
