#include "soc.h"

#define REG32(address) (*(volatile uint32_t *)(uintptr_t)(address))
#define SYS(offset) (ND_RNC406_SYSCTL0_BASE + (offset))
#define NPU_CORE1_BASE 0xB0030000u

static void settle(void)
{
    for (volatile uint32_t i = 0u; i < 32u; i++) {
    }
}

void nd_rnc406_npu_clock(int on)
{
    if (on) {
        REG32(SYS(ND_RNC406_SYSCTL_MOD4_CKE)) |= ND_RNC406_MOD4_NPU_CKE;
    } else {
        REG32(SYS(ND_RNC406_SYSCTL_MOD4_CKE)) &= ~ND_RNC406_MOD4_NPU_CKE;
    }
}

void nd_rnc406_npu_reset(void)
{
    REG32(SYS(ND_RNC406_SYSCTL_MOD4_RST)) |= ND_RNC406_MOD4_NPU_RST_REQ;
    settle();
    REG32(SYS(ND_RNC406_SYSCTL_MOD4_RST)) &= ~ND_RNC406_MOD4_NPU_RST_REQ;
    settle();
}

volatile uint32_t *nd_rnc406_npu_window(void)
{
    uintptr_t base = (nd_rnc406_core_id() == (uint32_t)ND_RNC406_CORE1)
                         ? NPU_CORE1_BASE
                         : ND_RNC406_NPU_BASE;
    return (volatile uint32_t *)base;
}
