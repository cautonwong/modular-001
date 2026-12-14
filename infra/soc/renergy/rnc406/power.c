#include "soc.h"

#define REG32(address) (*(volatile uint32_t *)(uintptr_t)(address))
#define PMU(offset) (ND_RNC406_PMU_LV_BASE + (offset))

#define PMU_WAIT_LOOPS 200000u

typedef struct {
    uint32_t ctrl;
    uint32_t status;
    uint32_t password;
} pmu_domain_t;

static int domain_info(nd_rnc406_power_domain_t domain, pmu_domain_t *info)
{
    switch (domain) {
    case ND_RNC406_POWER_CORE1:
        info->ctrl = ND_RNC406_PMU_PD_CORE1_CTRL;
        info->status = ND_RNC406_PMU_PD_CORE1_STATUS;
        info->password = ND_RNC406_PMU_PS_CORE1;
        return 0;
    case ND_RNC406_POWER_MEM:
        info->ctrl = ND_RNC406_PMU_PD_MEM_CTRL;
        info->status = 0x0Cu;
        info->password = ND_RNC406_PMU_PS_MEM;
        return 0;
    case ND_RNC406_POWER_LPRAM:
        info->ctrl = ND_RNC406_PMU_PD_LPRAM_CTRL;
        info->status = 0x14u;
        info->password = ND_RNC406_PMU_PS_LPRAM;
        return 0;
    default:
        return -1;
    }
}

int nd_rnc406_power_gate(nd_rnc406_power_domain_t domain, int on)
{
    pmu_domain_t info;
    uint32_t expected = on ? ND_RNC406_PMU_STATUS_POWERED : 0u;

    if (nd_rnc406_core_id() != (uint32_t)ND_RNC406_CORE0
        || domain_info(domain, &info) != 0) {
        return -1;
    }
    REG32(PMU(ND_RNC406_PMU_PASSWORD_CFG)) = ND_RNC406_PMU_PASSWORD;
    REG32(PMU(ND_RNC406_PMU_PD_CORE1_CTRL)) = 0u;
    REG32(PMU(ND_RNC406_PMU_PD_MEM_CTRL)) = 0u;
    REG32(PMU(ND_RNC406_PMU_PD_LPRAM_CTRL)) = 0u;
    REG32(PMU(info.ctrl)) =
        (info.password << 16)
        | (on ? ND_RNC406_PMU_CMD_POWER_ON : ND_RNC406_PMU_CMD_POWER_OFF);
    REG32(PMU(ND_RNC406_PMU_PWR_CMD_UPD)) =
        (ND_RNC406_PMU_PS_UPDATE << 16) | 1u;
    REG32(PMU(ND_RNC406_PMU_PASSWORD_CFG)) = 0u;  /* re-lock the PMU */
    for (uint32_t i = 0u; i < PMU_WAIT_LOOPS; i++) {
        if ((REG32(PMU(info.ctrl)) & 0xFFFFu) == 0u
            && (REG32(PMU(info.status)) & 0xFu) == expected) {
            return 0;
        }
    }
    return -2;
}

int nd_rnc406_release_core1(void)
{
    return nd_rnc406_power_gate(ND_RNC406_POWER_CORE1, 1);
}
