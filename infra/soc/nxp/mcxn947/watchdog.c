#include "soc.h"

static volatile uint32_t *reg32(uint32_t base, uint32_t offset)
{
    return (volatile uint32_t *)(uintptr_t)(base + offset);
}

static void wdt_feed(void)
{
    volatile uint32_t *feed = reg32(ND_MCXN947_WWDT0_BASE, 0x08u);
    uint32_t primask;

    __asm volatile("mrs %0, primask" : "=r"(primask));
    __asm volatile("cpsid i" ::: "memory");
    *feed = ND_MCXN947_WWDT_FEED_KEY1;
    *feed = ND_MCXN947_WWDT_FEED_KEY2;
    if ((primask & 1u) == 0u) {
        __asm volatile("cpsie i" ::: "memory");
    }
}

void nd_mcxn947_wdt_start(uint32_t timeout)
{
    volatile uint32_t *mod = reg32(ND_MCXN947_WWDT0_BASE, 0x00u);
    volatile uint32_t *tc = reg32(ND_MCXN947_WWDT0_BASE, 0x04u);

    *tc = timeout;
    *mod = ND_MCXN947_WWDT_MOD_WDEN;
    wdt_feed();
}

void nd_mcxn947_wdt_kick(void)
{
    wdt_feed();
}
