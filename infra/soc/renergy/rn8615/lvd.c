#include "soc.h"

#include "rn8615_regs.h"

/* LVDIN comes from the board's rectified-rail divider (board profile 2.3).
 * The block has no separate enable bit; LVDPWD=0 powers it up and the
 * threshold field selects the external LVDIN comparator. */
int nd_rn8615_lvd_enable(void)
{
    volatile uint32_t *ctrl = nd_rn8615_reg32(ND_RN8615_LVD_BASE,
                                              ND_RN8615_LVD_LVDCTRL);
    volatile uint32_t *pwd = nd_rn8615_reg32(ND_RN8615_LVD_BASE,
                                             ND_RN8615_LVD_LVDPWD);

    *pwd = 0u;
    *ctrl = (*ctrl & ~0xFu) | ND_RN8615_LVD_LVDS_LVDIN;
    return 0;
}

int nd_rn8615_lvd_triggered(void)
{
    volatile uint32_t *status = nd_rn8615_reg32(ND_RN8615_LVD_BASE,
                                                ND_RN8615_LVD_IF);

    return (*status & ND_RN8615_LVD_IF_LVDIF) != 0u;
}
