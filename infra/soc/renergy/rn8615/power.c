#include "soc.h"

#include "rn8615_regs.h"

/* Clock-gate based power control: the RN8615 package exposes module clocks,
 * not core power domains. The board gates Core1 through SYSTEM directly. */
void nd_rn8615_power_gate(nd_rn8615_gate_t gate, int on)
{
    volatile uint32_t *pmod0 = nd_rn8615_reg32(ND_RN8615_SYSTEM_BASE,
                                               ND_RN8615_SYS_PMOD0_CKE);
    volatile uint32_t *mod0 = nd_rn8615_reg32(ND_RN8615_SYSTEM_BASE,
                                              ND_RN8615_SYS_MOD0_CKE);
    volatile uint32_t *psw = nd_rn8615_reg32(ND_RN8615_SYSTEM_BASE,
                                             ND_RN8615_SYS_PSW1);
    uint32_t bit;

    switch (gate) {
    case ND_RN8615_GATE_WDT: bit = ND_RN8615_PMOD0_WDT; break;
    case ND_RN8615_GATE_MAILBOX: bit = ND_RN8615_PMOD0_MAILBOX; break;
    case ND_RN8615_GATE_SCU: bit = ND_RN8615_PMOD0_SCU; break;
    case ND_RN8615_GATE_GIC: bit = ND_RN8615_PMOD0_GIC; break;
    case ND_RN8615_GATE_GPIO: bit = ND_RN8615_PMOD0_GPIO; break;
    case ND_RN8615_GATE_M2M: bit = ND_RN8615_MOD0_M2M; break;
    default: bit = 0u; break;
    }

    *psw = ND_RN8615_SYS_PSW_UNLOCK;
    if (gate == ND_RN8615_GATE_UART0 || gate == ND_RN8615_GATE_UART1
        || gate == ND_RN8615_GATE_UART2) {
        uint32_t mask = ND_RN8615_MOD0_UART((uint32_t)gate
                                            - (uint32_t)ND_RN8615_GATE_UART0);
        if (on) {
            *mod0 |= mask;
        } else {
            *mod0 &= ~mask;
        }
    } else if (bit != 0u) {
        volatile uint32_t *target =
            gate == ND_RN8615_GATE_M2M ? mod0 : pmod0;
        if (on) {
            *target |= bit;
        } else {
            *target &= ~bit;
        }
    }
    *psw = 0u;
}
