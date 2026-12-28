#include "soc.h"

#define DMA_TIMEOUT_LOOPS 1000000u

static volatile uint32_t *reg32(uint32_t base, uint32_t offset)
{
    return (volatile uint32_t *)(uintptr_t)(base + offset);
}

static volatile uint16_t *reg16(uint32_t base, uint32_t offset)
{
    return (volatile uint16_t *)(uintptr_t)(base + offset);
}

/* One-shot eDMA3/4 channel 0 memory copy. The channel register block starts
 * at +0x1000: CH_CSR is at +0x00 and TCD0_SADDR at +0x20. Returns 0 when the
 * transfer completes and -1 when the channel errors or times out. */
int nd_mcxn947_dma_copy(volatile void *dst, const volatile void *src,
                        uint32_t bytes)
{
    uint32_t channel = ND_MCXN947_DMA0_BASE + ND_MCXN947_DMA_CH_BASE_OFFSET;

    if (dst == NULL || src == NULL || bytes == 0u
        || bytes > 0x3FFFFFFFu) {
        return -1;
    }
    *reg32(channel, ND_MCXN947_DMA_CH_CSR_OFFSET) = 0u;
    *reg32(channel, ND_MCXN947_DMA_CH_INT_OFFSET) = 1u;
    *reg32(channel, ND_MCXN947_DMA_CH_ES_OFFSET) = 0xFFFFFFFFu;

    *reg32(channel, ND_MCXN947_DMA_TCD_SADDR_OFFSET) =
        (uint32_t)(uintptr_t)src;
    *reg16(channel, ND_MCXN947_DMA_TCD_SOFF_OFFSET) = 1u;
    *reg16(channel, ND_MCXN947_DMA_TCD_ATTR_OFFSET) = 0u; /* 8-bit both */
    *reg32(channel, ND_MCXN947_DMA_TCD_NBYTES_OFFSET) = bytes;
    *reg32(channel, ND_MCXN947_DMA_TCD_SLAST_OFFSET) = 0u;
    *reg32(channel, ND_MCXN947_DMA_TCD_DADDR_OFFSET) =
        (uint32_t)(uintptr_t)dst;
    *reg16(channel, ND_MCXN947_DMA_TCD_DOFF_OFFSET) = 1u;
    *reg16(channel, ND_MCXN947_DMA_TCD_CITER_OFFSET) = 1u;
    *reg32(channel, ND_MCXN947_DMA_TCD_DLAST_OFFSET) = 0u;
    *reg16(channel, ND_MCXN947_DMA_TCD_BITER_OFFSET) = 1u;
    *reg16(channel, ND_MCXN947_DMA_TCD_CSR_OFFSET) =
        ND_MCXN947_DMA_TCD_CSR_START | ND_MCXN947_DMA_TCD_CSR_DREQ;
    *reg32(channel, ND_MCXN947_DMA_CH_CSR_OFFSET) = ND_MCXN947_DMA_CH_CSR_ERQ;

    for (uint32_t guard = 0u; guard < DMA_TIMEOUT_LOOPS; guard++) {
        uint32_t csr = *reg32(channel, ND_MCXN947_DMA_CH_CSR_OFFSET);
        uint32_t es = *reg32(channel, ND_MCXN947_DMA_CH_ES_OFFSET);

        if ((es & ND_MCXN947_DMA_CH_ES_ERR) != 0u) {
            return -1;
        }
        if ((csr & ND_MCXN947_DMA_CH_CSR_ACTIVE) != 0u) {
            continue;
        }
        return (csr & ND_MCXN947_DMA_CH_CSR_DONE) != 0u ? 0 : -1;
    }
    return -1;
}
