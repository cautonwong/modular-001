#include "soc.h"

#define REG32(address) (*(volatile uint32_t *)(uintptr_t)(address))
#define LVD(offset) (ND_RNC406_CMP_LVD_BASE + (offset))

int nd_rnc406_lvd_enable(unsigned level)
{
    /* The manual exposes only the filter count on this die revision; the
     * threshold level has no documented register field. Level 0 means the
     * fixed threshold. */
    if (level != 0u) {
        return -1;
    }
    REG32(LVD(ND_RNC406_LVD_CTL)) = ND_RNC406_LVD_CTL_FILTER(0x64u << 0);
    REG32(LVD(ND_RNC406_LVD_PWD)) = 0u;
    REG32(LVD(ND_RNC406_LVDCMP_IE)) |= ND_RNC406_LVD_IE_LVDIE;
    return 0;
}

int nd_rnc406_lvd_triggered(void)
{
    uint32_t status = REG32(LVD(ND_RNC406_LVDCMP_IF));
    return (status & (ND_RNC406_LVD_IF_LVDIF
                      | ND_RNC406_LVD_IF_LVD_STA)) != 0u;
}
