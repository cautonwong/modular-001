#include "soc.h"

#define TCD_BASE_OFFSET 0x1000u

static volatile uint32_t *reg32(uint32_t base, uint32_t offset)
{
    return (volatile uint32_t *)(uintptr_t)(base + offset);
}

static volatile uint8_t *reg8(uint32_t base, uint32_t offset)
{
    return (volatile uint8_t *)(uintptr_t)(base + offset);
}

/* One-shot eDMA channel 0 memory copy. The product board replaces this with
 * its non-blocking transfer state machine. */
void nd_mcxn947_dma_copy(volatile void *dst, const volatile void *src,
                         uint32_t bytes)
{
    uint32_t tcd = ND_MCXN947_DMA0_BASE + TCD_BASE_OFFSET;

    *reg32(tcd, 0x00u) = (uint32_t)(uintptr_t)src;  /* SADDR */
    *reg32(tcd, 0x04u) = 1u;                        /* SOFF */
    *reg32(tcd, 0x08u) = 0x00000101u;               /* ATTR: 8-bit both */
    *reg32(tcd, 0x0Cu) = 0u;                        /* SLAST */
    *reg32(tcd, 0x10u) = (uint32_t)(uintptr_t)dst;  /* DADDR */
    *reg32(tcd, 0x14u) = 1u;                        /* DOFF */
    *reg32(tcd, 0x18u) = 0u;                        /* DLAST_SGA */
    *reg32(tcd, 0x1Cu) = ND_MCXN947_DMA_TCD_CSR_START
                         | ND_MCXN947_DMA_TCD_CSR_DREQ;
    *reg32(tcd, 0x20u) = bytes;                     /* CITER */
    *reg32(tcd, 0x24u) = 1u;                        /* BITER */
    *reg8(ND_MCXN947_DMA0_BASE, 0x1Bu) = 0u;        /* SERQ: channel 0 */
    for (uint32_t guard = 0; guard < 1000000u; guard++) {
        if ((*reg32(ND_MCXN947_DMA0_BASE, 0x24u) & 1u) != 0u) {
            *reg8(ND_MCXN947_DMA0_BASE, 0x1Eu) = 0u; /* CINT */
            return;
        }
    }
}
