#include "soc.h"

#define REG8(address) (*(volatile uint8_t *)(uintptr_t)(address))
#define CLIC(offset) (ND_RNC406_CLIC_BASE + (offset))
#define MTIMER(offset) (ND_RNC406_MTIMER_BASE + (offset))
#define REG32(address) (*(volatile uint32_t *)(uintptr_t)(address))

#define MSTATUS_MIE 0x00000008u
#define MIE_MTIE    0x00000080u
#define MIE_MEIE    0x00000800u
#define ND_RNC406_MTIME_READ_LOOPS 255u

__attribute__((weak)) void nd_rnc406_mtimer_irq(void)
{
    /* No consumer installed a tick source: mask it instead of storming. */
    __asm volatile("csrc mie, %0" : : "r"(MIE_MTIE));
}

__attribute__((weak)) void nd_rnc406_msip_irq(void)
{
}

__attribute__((weak)) int nd_rnc406_irq_dispatch(unsigned irq)
{
    (void)irq;
    return 0;
}

void nd_rnc406_irq_enable(unsigned irq, int on)
{
    if (irq >= ND_RNC406_IRQ_COUNT) {
        return;
    }
    REG8(CLIC(ND_RNC406_CLIC_INT_IE + irq * ND_RNC406_CLIC_STRIDE)) =
        on ? 1u : 0u;
    if (on) {
        __asm volatile("csrs mie, %0" : : "r"(MIE_MEIE));
    }
}

void nd_rnc406_irq_global(int on)
{
    if (on) {
        __asm volatile("csrs mstatus, %0" : : "r"(MSTATUS_MIE));
    } else {
        __asm volatile("csrc mstatus, %0" : : "r"(MSTATUS_MIE));
    }
}

uint32_t nd_rnc406_irq_pending(void)
{
    for (unsigned irq = 0u; irq < ND_RNC406_IRQ_COUNT; irq++) {
        if ((REG8(CLIC(ND_RNC406_CLIC_INT_IP + irq * ND_RNC406_CLIC_STRIDE))
             & 1u) != 0u) {
            return irq + 1u;
        }
    }
    return 0u;
}

uint32_t nd_rnc406_irq_claim(void)
{
    for (unsigned irq = 0u; irq < ND_RNC406_IRQ_COUNT; irq++) {
        if ((REG8(CLIC(ND_RNC406_CLIC_INT_IP + irq * ND_RNC406_CLIC_STRIDE))
             & 1u) != 0u
            && (REG8(CLIC(ND_RNC406_CLIC_INT_IE
                          + irq * ND_RNC406_CLIC_STRIDE)) & 1u) != 0u) {
            return irq + 1u;
        }
    }
    return 0u;
}

void nd_rnc406_trap_dispatch(uint32_t mcause, uint32_t mepc)
{
    if ((mcause & 0x80000000u) != 0u) {
        uint32_t cause = mcause & 0x7FFFFFFFu;
        if (cause == ND_RNC406_MCAUSE_MTI) {
            nd_rnc406_mtimer_irq();
            return;
        }
        if (cause == ND_RNC406_MCAUSE_MSI) {
            REG32(MTIMER(ND_RNC406_MSIP)) = 0u;
            nd_rnc406_msip_irq();
            return;
        }
        if (cause == ND_RNC406_MCAUSE_MEI) {
            for (uint32_t budget = 0u; budget < ND_RNC406_IRQ_COUNT;
                 budget++) {
                uint32_t claim = nd_rnc406_irq_claim();
                if (claim == 0u) {
                    break;
                }
                if (nd_rnc406_irq_dispatch(claim - 1u) == 0) {
                    /* An unhandled level source would re-enter forever. */
                    REG8(CLIC(ND_RNC406_CLIC_INT_IE
                              + (claim - 1u) * ND_RNC406_CLIC_STRIDE)) = 0u;
                }
            }
            return;
        }
        return;
    }
    nd_rnc406_exception_hook(mcause, mepc);
}

void nd_rnc406_mtimer_set(uint64_t deadline)
{
    volatile uint32_t *compare =
        (volatile uint32_t *)(uintptr_t)MTIMER(ND_RNC406_MTIMECMP);
    compare[1] = 0xFFFFFFFFu;
    compare[0] = (uint32_t)deadline;
    compare[1] = (uint32_t)(deadline >> 32);
}

uint64_t nd_rnc406_mtimer_now(void)
{
    volatile uint32_t *time =
        (volatile uint32_t *)(uintptr_t)MTIMER(ND_RNC406_MTIME);
    uint32_t high;
    uint32_t low;
    uint32_t spins;

    for (spins = 0u; spins < ND_RNC406_MTIME_READ_LOOPS; spins++) {
        high = time[1];
        low = time[0];
        if (high == time[1]) {
            break;
        }
    }
    return ((uint64_t)high << 32) | low;
}

void nd_rnc406_mtimer_irq_enable(int on)
{
    if (on) {
        __asm volatile("csrs mie, %0" : : "r"(MIE_MTIE));
    } else {
        __asm volatile("csrc mie, %0" : : "r"(MIE_MTIE));
    }
}
