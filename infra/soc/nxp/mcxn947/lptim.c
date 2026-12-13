#include "soc.h"

static volatile uint32_t *reg32(uint32_t base, uint32_t offset)
{
    return (volatile uint32_t *)(uintptr_t)(base + offset);
}

void nd_mcxn947_lptim_start(void)
{
    volatile uint32_t *psr = reg32(ND_MCXN947_LPTMR0_BASE, 0x04u);
    volatile uint32_t *csr = reg32(ND_MCXN947_LPTMR0_BASE, 0x00u);

    /* 32 kHz LPO, no prescale: one count per 30.5 us. */
    *psr = ND_MCXN947_LPTMR_PSR_PCS_32K;
    *csr = ND_MCXN947_LPTMR_CSR_TEN | ND_MCXN947_LPTMR_CSR_TFC;
}

uint32_t nd_mcxn947_lptim_raw(void)
{
    return *reg32(ND_MCXN947_LPTMR0_BASE, 0x0Cu);
}

int nd_mcxn947_lptim_is_lse(void)
{
    /* LPTMR runs from the on-chip 32 kHz LPO in this minimal package, so the
     * timebase reports the RC source until a board wires an external 32 kHz
     * crystal and overrides the health check. */
    return 0;
}
