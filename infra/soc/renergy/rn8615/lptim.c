#include "soc.h"

#include "rn8615_regs.h"

#define ND_RN8615_LPTIM_READ_LOOPS 255u

/* SysTimer runs from the core-local 32.768 kHz source after reset. The
 * compare value is programmed once here; the vector handler advances it by a
 * compile-time period, so no mutable state is needed in infra/. */
int nd_rn8615_lptim_start(uint32_t ticks)
{
    volatile uint32_t *timer = nd_rn8615_reg32(ND_RN8615_SYSTIMER_BASE,
                                               ND_RN8615_MTIMER_LO);
    volatile uint32_t *cmp = nd_rn8615_reg32(ND_RN8615_SYSTIMER_BASE,
                                             ND_RN8615_MTIMECMP_LO);
    uint64_t next;
    uint32_t high;
    uint32_t low;
    uint32_t spins;

    if (ticks == 0u) {
        ticks = ND_RN8615_SYSTIMER_TICK;
    }
    for (spins = 0u; spins < ND_RN8615_LPTIM_READ_LOOPS; spins++) {
        high = timer[1];
        low = timer[0];
        if (high == timer[1]) {
            break;
        }
    }
    next = ((uint64_t)high << 32) | low;
    next += ticks;
    cmp[1] = 0xFFFFFFFFu;
    cmp[0] = (uint32_t)next;
    cmp[1] = (uint32_t)(next >> 32);
    return nd_rn8615_irq_enable(ND_RN8615_IRQ_SYSTIMER, 0,
                                ND_RN8615_CLIC_LEVEL_HIGH);
}

uint32_t nd_rn8615_lptim_raw(void)
{
    return *nd_rn8615_reg32(ND_RN8615_SYSTIMER_BASE, ND_RN8615_MTIMER_LO);
}

uint64_t nd_rn8615_lptim_raw64(void)
{
    volatile uint32_t *timer = nd_rn8615_reg32(ND_RN8615_SYSTIMER_BASE,
                                               ND_RN8615_MTIMER_LO);
    uint32_t high;
    uint32_t low;
    uint32_t spins;

    for (spins = 0u; spins < ND_RN8615_LPTIM_READ_LOOPS; spins++) {
        high = timer[1];
        low = timer[0];
        if (high == timer[1]) {
            break;
        }
    }
    return ((uint64_t)high << 32) | low;
}
