#include "soc.h"

#define REG32(address) (*(volatile uint32_t *)(uintptr_t)(address))

uint32_t nd_rnc406_core_id(void)
{
    uint32_t hart;
    __asm volatile("csrr %0, mhartid" : "=r"(hart));
    return hart & 1u;
}

void nd_rnc406_system_init(void)
{
    if (nd_rnc406_core_id() == (uint32_t)ND_RNC406_CORE0) {
        /* Core0 owns the dual-core clock tree, PMU and the monotonic
         * timebase. Core1 must not touch the Core0-private clock registers. */
        nd_rnc406_clock_init();
        nd_rnc406_mpu_setup();
        nd_rnc406_lvd_enable(0u);
        nd_rnc406_startup_install_trap();
    } else {
        nd_rnc406_mpu_setup();
        nd_rnc406_startup_install_trap();
    }
}
