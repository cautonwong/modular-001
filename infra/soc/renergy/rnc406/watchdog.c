#include "soc.h"

#define REG32(address) (*(volatile uint32_t *)(uintptr_t)(address))
#define WDT(offset) (ND_RNC406_WDT0_BASE + (offset))

#define WDT_WAIT_LOOPS 100000u

static const uint32_t k_timeout_ms[8] = {
    16u, 32u, 125u, 500u, 1000u, 2000u, 4000u, 8000u
};

static int wdt_wait_idle(void)
{
    for (uint32_t i = 0u; i < WDT_WAIT_LOOPS; i++) {
        if ((REG32(WDT(ND_RNC406_WDT_EN)) & ND_RNC406_WDT_WR_BUSY) == 0u) {
            return 0;
        }
    }
    return -1;
}

int nd_rnc406_wdt_start(uint32_t timeout_ms)
{
    uint32_t index = 7u;

    for (uint32_t i = 0u; i < 8u; i++) {
        if (timeout_ms <= k_timeout_ms[i]) {
            index = i;
            break;
        }
    }
    REG32(WDT(ND_RNC406_WDT_PASS)) = ND_RNC406_WDT_PASS_UNLOCK;
    REG32(WDT(ND_RNC406_WDT_PASS)) = ND_RNC406_WDT_PASS_WRITE;
    if (wdt_wait_idle() != 0) {
        return -1;
    }
    REG32(WDT(ND_RNC406_WDT_CTL)) =
        ND_RNC406_WDT_CTL_WINDOW_100 | ND_RNC406_WDT_CTL_NODIV | index;
    if (wdt_wait_idle() != 0) {
        return -1;
    }
    REG32(WDT(ND_RNC406_WDT_EN)) = ND_RNC406_WDT_KICK;
    return 0;
}

void nd_rnc406_wdt_kick(void)
{
    if (wdt_wait_idle() == 0) {
        REG32(WDT(ND_RNC406_WDT_EN)) = ND_RNC406_WDT_KICK;
    }
}
