#include "soc.h"

#define REG32(address) (*(volatile uint32_t *)(uintptr_t)(address))
#define TC(base, offset) ((base) + (offset))

void nd_rnc406_tc_start(uintptr_t base, uint32_t prescale, uint32_t ticks,
                        int one_shot)
{
    uint32_t control;

    REG32(TC(base, ND_RNC406_TC_CTRL)) = 0u;
    REG32(TC(base, ND_RNC406_TC_PS)) = prescale & 0xFFFFu;
    REG32(TC(base, ND_RNC406_TC_DN)) = ticks;
    /* Internal system clock, no external trigger. */
    REG32(TC(base, ND_RNC406_TC_CCFG)) &= ~1u;
    REG32(TC(base, ND_RNC406_TC_STA)) = ND_RNC406_TC_STA_OVF;
    REG32(TC(base, ND_RNC406_TC_IE)) = ND_RNC406_TC_IE_OVIE;
    control = ND_RNC406_TC_CTRL_START;
    if (one_shot) {
        control |= ND_RNC406_TC_CTRL_OPS;
    }
    REG32(TC(base, ND_RNC406_TC_CTRL)) = control;
}

void nd_rnc406_tc_stop(uintptr_t base)
{
    REG32(TC(base, ND_RNC406_TC_CTRL)) &= ~ND_RNC406_TC_CTRL_START;
}

uint32_t nd_rnc406_tc_count(uintptr_t base)
{
    return REG32(TC(base, ND_RNC406_TC_CNT));
}

int nd_rnc406_tc_expired(uintptr_t base)
{
    if ((REG32(TC(base, ND_RNC406_TC_STA)) & ND_RNC406_TC_STA_OVF) == 0u) {
        return 0;
    }
    REG32(TC(base, ND_RNC406_TC_STA)) = ND_RNC406_TC_STA_OVF;
    return 1;
}
