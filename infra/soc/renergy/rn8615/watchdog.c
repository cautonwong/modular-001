#include "soc.h"

#include "rn8615_regs.h"

/* WDT overflow codes: 000 = 15.625 ms doubling to 111 = 8 s. */
static const uint16_t overflow_ms_table[8] = {
    15u, 31u, 125u, 500u, 1000u, 2000u, 4000u, 8000u
};

#define ND_RN8615_WDT_WAIT_LOOPS 16384u

static void wdt_wait_idle(void)
{
    volatile uint32_t *en = nd_rn8615_reg32(ND_RN8615_WDT_BASE,
                                            ND_RN8615_WDT_EN);

    for (uint32_t spins = 0u; spins < ND_RN8615_WDT_WAIT_LOOPS; spins++) {
        if ((*en & 0x100u) == 0u) {
            return;
        }
    }
}

void nd_rn8615_wdt_start(uint32_t overflow_ms)
{
    volatile uint32_t *en = nd_rn8615_reg32(ND_RN8615_WDT_BASE,
                                            ND_RN8615_WDT_EN);
    volatile uint32_t *ctl = nd_rn8615_reg32(ND_RN8615_WDT_BASE,
                                             ND_RN8615_WDT_CTL);
    volatile uint32_t *pass = nd_rn8615_reg32(ND_RN8615_WDT_BASE,
                                              ND_RN8615_WDT_PASS);
    uint32_t code;

    for (code = 0u; code < 7u; code++) {
        if (overflow_ms_table[code] >= overflow_ms) {
            break;
        }
    }
    wdt_wait_idle();
    *pass = ND_RN8615_WDT_PASS_KEY1;
    *pass = ND_RN8615_WDT_PASS_KEY2;
    *ctl = (*ctl & ~0x7u) | code;
    *en = ND_RN8615_WDT_EN_RELOAD;
    wdt_wait_idle();
}

void nd_rn8615_wdt_kick(void)
{
    volatile uint32_t *en = nd_rn8615_reg32(ND_RN8615_WDT_BASE,
                                            ND_RN8615_WDT_EN);

    wdt_wait_idle();
    *en = ND_RN8615_WDT_EN_RELOAD;
    wdt_wait_idle();
}
