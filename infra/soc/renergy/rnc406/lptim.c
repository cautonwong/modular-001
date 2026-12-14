#include "soc.h"

#define REG32(address) (*(volatile uint32_t *)(uintptr_t)(address))
#define LPT(offset) (ND_RNC406_LPTIMER_BASE + (offset))

void nd_rnc406_lptim_start(uint32_t ticks, int periodic)
{
    uint32_t control = ND_RNC406_LPTIMER_CTRL_IRQEN;

    ticks &= ND_RNC406_LPTIMER_DN_MASK;
    if (ticks == 0u) {
        ticks = 1u;
    }
    REG32(LPT(ND_RNC406_LPTIMER_CTRL)) = 0u;
    REG32(LPT(ND_RNC406_LPTIMER_IF)) = ND_RNC406_LPTIMER_IF_OV;
    REG32(LPT(ND_RNC406_LPTIMER_DN)) = ticks;
    if (periodic) {
        control |= ND_RNC406_LPTIMER_CTRL_PERIOD;
    }
    REG32(LPT(ND_RNC406_LPTIMER_CTRL)) =
        control | ND_RNC406_LPTIMER_CTRL_EN;
}

uint32_t nd_rnc406_lptim_raw(void)
{
    return REG32(LPT(ND_RNC406_LPTIMER_VAL));
}

int nd_rnc406_lptim_is_lse(void)
{
    /* The reference board has no external 32.768 kHz crystal; LPTIMER runs
     * from the internal RCL. A board with LSE overrides this predicate. */
    return 0;
}
