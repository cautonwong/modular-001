#include "soc.h"

static volatile uint32_t *reg32(uint32_t base, uint32_t offset)
{
    return (volatile uint32_t *)(uintptr_t)(base + offset);
}

static void set_divider(uint32_t offset, uint32_t divide)
{
    volatile uint32_t *unlock =
        reg32(ND_MCXN947_SYSCON0_BASE, ND_MCXN947_SYSCON_CLKUNLOCK_OFFSET);
    volatile uint32_t *divider = reg32(ND_MCXN947_SYSCON0_BASE, offset);

    *unlock = ND_MCXN947_SYSCON_CLKUNLOCK_UNLOCK;
    __asm volatile("dsb 0xf" ::: "memory");
    *divider = divide;
    __asm volatile("dsb 0xf" ::: "memory");
    *unlock = ND_MCXN947_SYSCON_CLKUNLOCK_LOCK;
}

void nd_mcxn947_clock_init(void)
{
    set_divider(ND_MCXN947_SYSCON_AHBCLKDIV_OFFSET, 1u);
    set_divider(ND_MCXN947_SYSCON_SLOWCLKDIV_OFFSET, 4u);
}

int nd_mcxn947_clock_set_profile(nd_mcxn947_clock_profile_t profile)
{
    switch (profile) {
    case ND_MCXN947_CLOCK_RUN_HF:
        set_divider(ND_MCXN947_SYSCON_AHBCLKDIV_OFFSET, 1u);
        set_divider(ND_MCXN947_SYSCON_SLOWCLKDIV_OFFSET, 4u);
        break;
    case ND_MCXN947_CLOCK_RUN_LP:
        set_divider(ND_MCXN947_SYSCON_AHBCLKDIV_OFFSET, 2u);
        set_divider(ND_MCXN947_SYSCON_SLOWCLKDIV_OFFSET, 8u);
        break;
    case ND_MCXN947_CLOCK_BATTERY:
        set_divider(ND_MCXN947_SYSCON_AHBCLKDIV_OFFSET, 4u);
        set_divider(ND_MCXN947_SYSCON_SLOWCLKDIV_OFFSET, 16u);
        break;
    default:
        return -1;
    }
    return 0;
}
