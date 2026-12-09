#include "soc.h"

static volatile uint32_t *reg32(uint32_t base, uint32_t offset)
{
    return (volatile uint32_t *)(uintptr_t)(base + offset);
}

void nd_mcxn947_wdt_start(uint32_t timeout)
{
    volatile uint32_t *mod = reg32(ND_MCXN947_WWDT0_BASE, 0x00u);
    volatile uint32_t *tc = reg32(ND_MCXN947_WWDT0_BASE, 0x04u);
    volatile uint32_t *feed = reg32(ND_MCXN947_WWDT0_BASE, 0x08u);

    *tc = timeout;
    *mod = ND_MCXN947_WWDT_MOD_WDEN;
    *feed = ND_MCXN947_WWDT_FEED_KEY;
}

void nd_mcxn947_wdt_kick(void)
{
    *reg32(ND_MCXN947_WWDT0_BASE, 0x08u) = ND_MCXN947_WWDT_FEED_KEY;
}
