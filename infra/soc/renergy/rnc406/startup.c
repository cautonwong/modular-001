#include "soc.h"

/* The reset entry lives in startup.S. This translation unit owns the C-side
 * fault park and publishes the trap vector for bare-metal images. */
void nd_rnc406_trap_entry(void);

void nd_rnc406_startup_install_trap(void)
{
    __asm volatile("csrw mtvec, %0" : : "r"(nd_rnc406_trap_entry));
}

__attribute__((weak)) void Default_Handler(void)
{
    for (;;) {
    }
}

__attribute__((weak)) void nd_rnc406_exception_hook(uint32_t mcause,
                                                    uint32_t mepc)
{
    (void)mcause;
    (void)mepc;
    /* A synchronous fault has no safe resume point in this minimal package. */
    for (;;) {
    }
}
