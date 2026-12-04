#include "soc.h"

static volatile uint32_t *reg32(uint32_t base, uint32_t offset)
{
    return (volatile uint32_t *)(uintptr_t)(base + offset);
}

void nd_mcxn947_lvd_enable(unsigned level)
{
    volatile uint32_t *cfg = reg32(ND_MCXN947_SPC0_BASE, 0x100u);

    *cfg |= ND_MCXN947_SPC_ACTIVE_CORE_LVDE
            | ND_MCXN947_SPC_ACTIVE_SYS_LVDE
            | (level & 0x3u);
}

int nd_mcxn947_lvd_triggered(void)
{
    return (*reg32(ND_MCXN947_SPC0_BASE, 0x130u)
            & (ND_MCXN947_SPC_VD_STAT_CORE
               | ND_MCXN947_SPC_VD_STAT_SYS)) != 0u ? 1 : 0;
}
