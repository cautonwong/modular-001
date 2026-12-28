#include "soc.h"

#include <stddef.h>

#include "rn8615_regs.h"

#if defined(ND_RN8615_CORE1)
#define ND_RN8615_SRAM_SPAN ND_RN8615_CORE1_RAM_BYTES
#else
#define ND_RN8615_SRAM_SPAN ND_RN8615_CORE0_RAM_BYTES
#endif

static uint32_t sram_base(void)
{
#if defined(ND_RN8615_CORE1)
    return ND_RN8615_CORE1_RAM_BASE;
#else
    return ND_RN8615_CORE0_RAM_BASE;
#endif
}

static int in_local_sram(uintptr_t address, uint32_t length)
{
    uintptr_t base = sram_base();

    return address >= base && address + length >= address
           && address + length <= base + ND_RN8615_SRAM_SPAN;
}

/* M2M moves bytes inside the local SRAM. SADDR/DADDR are SRAM offsets in the
 * low 18 bits (manual 14.6.4), so the upper address bits are dropped. */
int nd_rn8615_dma_copy(void *dst, const void *src, uint32_t length)
{
    volatile uint32_t *mode = nd_rn8615_reg32(ND_RN8615_M2M_BASE,
                                              ND_RN8615_M2M_MODE);
    volatile uint32_t *ctrl = nd_rn8615_reg32(ND_RN8615_M2M_BASE,
                                              ND_RN8615_M2M_CTRL);
    volatile uint32_t *iflag = nd_rn8615_reg32(ND_RN8615_M2M_BASE,
                                               ND_RN8615_M2M_IF);
    uint32_t spins;

    if (dst == NULL || src == NULL || length == 0u
        || (((uintptr_t)src | (uintptr_t)dst | (uintptr_t)length) & 3u) != 0u
        || !in_local_sram((uintptr_t)dst, length)
        || !in_local_sram((uintptr_t)src, length)) {
        return -1;
    }
    *mode = ND_RN8615_M2M_MODE_4B;
    *nd_rn8615_reg32(ND_RN8615_M2M_BASE, ND_RN8615_M2M_SADDR) =
        (uint32_t)(uintptr_t)src & 0x3FFFFu;
    *nd_rn8615_reg32(ND_RN8615_M2M_BASE, ND_RN8615_M2M_DADDR) =
        (uint32_t)(uintptr_t)dst & 0x3FFFFu;
    *nd_rn8615_reg32(ND_RN8615_M2M_BASE, ND_RN8615_M2M_ILEN) = length;
    *iflag = ND_RN8615_M2M_IF_DONE;
    *ctrl = ND_RN8615_M2M_CTRL_EN;
    for (spins = 0u; spins < 1000000u; spins++) {
        if ((*ctrl & ND_RN8615_M2M_CTRL_EN) == 0u) {
            break;
        }
    }
    *iflag = ND_RN8615_M2M_IF_DONE;
    return (*ctrl & ND_RN8615_M2M_CTRL_EN) == 0u ? 0 : -1;
}
