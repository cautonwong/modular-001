#include "soc.h"

#define REG32(address) (*(volatile uint32_t *)(uintptr_t)(address))
#define SYS(offset) (ND_RNC406_SYSCTL0_BASE + (offset))

static void settle(void)
{
    for (uint32_t i = 0u; i < 64u; i++) {
        __asm volatile("nop");
    }
}

void nd_rnc406_clock_init(void)
{
    /* Keep the reset RCH source, run both cores from it undivided, and open
     * the peripheral gates the port uses. HOSC/PLL programming is a board
     * clock-tree decision and is intentionally not guessed here. */
    REG32(SYS(ND_RNC406_SYSCTL_RCH_CTL)) &= ~ND_RNC406_RCH_PD;
    settle();
    REG32(SYS(ND_RNC406_SYSCTL_CORE_DIV)) = ND_RNC406_CORE_DIV_1_1;
    REG32(SYS(ND_RNC406_SYSCTL_CLK_SEL)) =
        ND_RNC406_CLK_SEL_DIV(0u) | ND_RNC406_CLK_SEL_SRC(
            ND_RNC406_MAIN_CLK_SEL_RCH);
    settle();

    REG32(SYS(ND_RNC406_SYSCTL_PMOD0_CKE)) |=
        ND_RNC406_PMOD_LPTIMER_CKE | ND_RNC406_PMOD_GPIO_CKE
        | ND_RNC406_PMOD_GIC_CKE | ND_RNC406_PMOD_SCU_CKE
        | ND_RNC406_PMOD_MAILBOX_CKE | ND_RNC406_PMOD_WDT_CKE;
    REG32(SYS(ND_RNC406_SYSCTL_MOD0_CKE)) |=
        ND_RNC406_MOD0_UART0_CKE | ND_RNC406_MOD0_TC0_CKE
        | ND_RNC406_MOD0_TC1_CKE;
    REG32(SYS(ND_RNC406_SYSCTL_MOD4_CKE)) |= ND_RNC406_MOD4_NPU_CKE;
}

int nd_rnc406_clock_set_profile(nd_rnc406_clock_profile_t profile)
{
    uint32_t select;
    uint32_t core_div;

    switch (profile) {
    case ND_RNC406_CLOCK_RUN_HF:
        select = ND_RNC406_MAIN_CLK_SEL_RCH;
        core_div = ND_RNC406_CORE_DIV_1_1;
        break;
    case ND_RNC406_CLOCK_RUN_LP:
    case ND_RNC406_CLOCK_BATTERY:
        select = ND_RNC406_MAIN_CLK_SEL_RCL;
        core_div = ND_RNC406_CORE_DIV_1_1;
        break;
    default:
        return -1;
    }
    if (select == ND_RNC406_MAIN_CLK_SEL_RCH) {
        REG32(SYS(ND_RNC406_SYSCTL_RCH_CTL)) &= ~ND_RNC406_RCH_PD;
    }
    settle();
    REG32(SYS(ND_RNC406_SYSCTL_CORE_DIV)) = core_div;
    REG32(SYS(ND_RNC406_SYSCTL_CLK_SEL)) =
        ND_RNC406_CLK_SEL_DIV(0u) | ND_RNC406_CLK_SEL_SRC(select);
    settle();
    if (profile == ND_RNC406_CLOCK_BATTERY) {
        REG32(SYS(ND_RNC406_SYSCTL_MOD4_CKE)) &= ~ND_RNC406_MOD4_NPU_CKE;
    }
    return 0;
}
