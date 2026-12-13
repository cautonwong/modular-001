#include "soc.h"

static volatile uint32_t *reg32(uint32_t base, uint32_t offset)
{
    return (volatile uint32_t *)(uintptr_t)(base + offset);
}

void nd_mcxn947_power_gate(nd_mcxn947_power_domain_t domain, int on)
{
    volatile uint32_t *sc = reg32(ND_MCXN947_SPC0_BASE, 0x10u);

    switch (domain) {
    case ND_MCXN947_POWER_SRAM0:
        if (on) {
            *sc |= ND_MCXN947_SPC_SC_SRAM0;
        } else {
            *sc &= ~ND_MCXN947_SPC_SC_SRAM0;
        }
        break;
    case ND_MCXN947_POWER_SRAM1:
        if (on) {
            *sc |= ND_MCXN947_SPC_SC_SRAM1;
        } else {
            *sc &= ~ND_MCXN947_SPC_SC_SRAM1;
        }
        break;
    default:
        break;
    }
}
