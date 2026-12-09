#include "soc.h"

#define REG32(address) (*(volatile uint32_t *)(uintptr_t)(address))

static uintptr_t gic_base(void)
{
    /* Core1 cannot reach the Core0 private bus alias. */
    return (nd_rnc406_core_id() == (uint32_t)ND_RNC406_CORE1)
               ? ND_RNC406_GIC_CORE1_BASE
               : ND_RNC406_GIC_BASE;
}

#define GIC(offset) (gic_base() + (offset))

void nd_rnc406_doorbell(nd_rnc406_core_t target, uint32_t info)
{
    REG32(GIC(ND_RNC406_GIC_ICI_GEN)) =
        ((info & 0xFFu) << 24) | ((uint32_t)target & 1u);
}

int nd_rnc406_doorbell_take(nd_rnc406_core_t core)
{
    uint32_t offset = (core == ND_RNC406_CORE0)
                          ? ND_RNC406_GIC_CORE0_ICI_STA0
                          : ND_RNC406_GIC_CORE1_ICI_STA0;
    uint32_t status = REG32(GIC(offset));

    if ((status & ND_RNC406_GIC_ICI_STATUS) == 0u) {
        return -1;
    }
    /* W1C: writing the status bit acknowledges the doorbell. */
    REG32(GIC(offset)) = ND_RNC406_GIC_ICI_STATUS;
    return (int)((status >> 24) & 0xFFu);
}
