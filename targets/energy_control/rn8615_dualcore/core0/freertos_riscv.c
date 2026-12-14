#include "freertos_riscv.h"

#include "infra/soc/renergy/rn8615/soc.h"
#include "infra/soc/renergy/rn8615/rn8615_regs.h"

/* ECLIC ID7 is a machine-timer source; the port's trap handler dispatches it
 * by mcause == 0x80000007 once mtvec points at freertos_risc_v_trap_handler. */
void vPortSetupTimerInterrupt(void)
{
    volatile uint32_t *timer = nd_rn8615_reg32(ND_RN8615_SYSTIMER_BASE,
                                               ND_RN8615_MTIMER_LO);
    volatile uint32_t *cmp = nd_rn8615_reg32(ND_RN8615_SYSTIMER_BASE,
                                             ND_RN8615_MTIMECMP_LO);
    uint32_t high;
    uint32_t low;
    uint64_t now;

    do {
        high = timer[1];
        low = timer[0];
    } while (high != timer[1]);
    now = ((uint64_t)high << 32) | low;

    pullMachineTimerCompareRegister = (volatile uint64_t *)(uintptr_t)
        (ND_RN8615_SYSTIMER_BASE + ND_RN8615_MTIMECMP_LO);
    ullNextTime = now + uxTimerIncrementsForOneTick;
    cmp[1] = 0xFFFFFFFFu;
    cmp[0] = (uint32_t)ullNextTime;
    cmp[1] = (uint32_t)(ullNextTime >> 32);
    ullNextTime += uxTimerIncrementsForOneTick;

    /* Non-vector level IRQ: mtvec mode 0 is a plain trap entry, so the
     * vector table must not be consulted for this source. */
    *nd_rn8615_reg8(ND_RN8615_ECLIC_BASE, ND_RN8615_CLIC_INTATTR(
        ND_RN8615_IRQ_SYSTIMER)) = 0u;
    *nd_rn8615_reg8(ND_RN8615_ECLIC_BASE, ND_RN8615_CLIC_INTCTL(
        ND_RN8615_IRQ_SYSTIMER)) = ND_RN8615_CLIC_LEVEL_HIGH;
    *nd_rn8615_reg8(ND_RN8615_ECLIC_BASE, ND_RN8615_CLIC_INTIE(
        ND_RN8615_IRQ_SYSTIMER)) = 1u;
}

void nd_rn8615_freertos_init(void)
{
    uintptr_t handler = (uintptr_t)&freertos_risc_v_trap_handler;

    /* board_init() leaves mstatus.MIE set and the SysTimer armed; mask it
     * until the port has installed its handler and first task. */
    __asm volatile("csrci mstatus, 8" ::: "memory");
    __asm volatile("csrw mtvec, %0" : : "r"(handler & ~(uintptr_t)3u));
    __asm volatile("csrw 0x307, zero" ::: "memory");
    __asm volatile("csrs mie, %0" : : "r"(0x80u) : "memory");
}

/* The port's weak common handlers land here. The console and the AMP
 * doorbell poll in task context in this draft, so an unexpected external IRQ
 * is acknowledged and ignored. */
void freertos_risc_v_application_interrupt_handler(uint32_t cause)
{
    (void)cause;
}

void freertos_risc_v_application_exception_handler(uint32_t cause)
{
    (void)cause;
    for (;;) {
        __asm volatile("wfi");
    }
}
