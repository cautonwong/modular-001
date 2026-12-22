#include "soc.h"

#include <stdint.h>

#include "rn8615_regs.h"

#define ND_RN8615_TIMER_READ_LOOPS 255u

/* The vector table in startup.S points every unused ID at this handler. The
 * target may override any weak entry above; a fault parks the core instead of
 * returning into an unknown state. */
#define ND_RN8615_ISR __attribute__((interrupt("machine"), aligned(4)))

void nd_rn8615_default_isr(void) ND_RN8615_ISR;
void nd_rn8615_exception_entry(void)
    __attribute__((interrupt("machine"), aligned(64)));
void nd_rn8615_lptim_tick_hook(void);

void nd_rn8615_default_isr(void)
{
}

__attribute__((weak)) void nd_rn8615_software_isr(void) ND_RN8615_ISR;
__attribute__((weak)) void nd_rn8615_uart0_isr(void) ND_RN8615_ISR;
__attribute__((weak)) void nd_rn8615_uart1_isr(void) ND_RN8615_ISR;
__attribute__((weak)) void nd_rn8615_uart2_isr(void) ND_RN8615_ISR;
__attribute__((weak)) void nd_rn8615_mailbox_internal_isr(void) ND_RN8615_ISR;
__attribute__((weak)) void nd_rn8615_mailbox_host_isr(void) ND_RN8615_ISR;

void nd_rn8615_software_isr(void)
{
}

void nd_rn8615_uart0_isr(void)
{
}

void nd_rn8615_uart1_isr(void)
{
}

void nd_rn8615_uart2_isr(void)
{
}

void nd_rn8615_mailbox_internal_isr(void)
{
}

void nd_rn8615_mailbox_host_isr(void)
{
}

void nd_rn8615_timer_isr(void) ND_RN8615_ISR;
void nd_rn8615_timer_isr(void)
{
    volatile uint32_t *timer = nd_rn8615_reg32(ND_RN8615_SYSTIMER_BASE,
                                               ND_RN8615_MTIMER_LO);
    volatile uint32_t *cmp = nd_rn8615_reg32(ND_RN8615_SYSTIMER_BASE,
                                             ND_RN8615_MTIMECMP_LO);
    uint32_t high;
    uint32_t low;
    uint32_t spins;
    uint64_t next;

    for (spins = 0u; spins < ND_RN8615_TIMER_READ_LOOPS; spins++) {
        high = timer[1];
        low = timer[0];
        if (high == timer[1]) {
            break;
        }
    }
    next = ((uint64_t)high << 32) | low;
    next += ND_RN8615_SYSTIMER_TICK;
    cmp[1] = 0xFFFFFFFFu;
    cmp[0] = (uint32_t)next;
    cmp[1] = (uint32_t)(next >> 32);
    nd_rn8615_lptim_tick_hook();
}

/* The timer period is a build-time product decision, so the ISR carries no
 * mutable state. The weak hook lets the target count ticks in its own root. */
__attribute__((weak)) void nd_rn8615_lptim_tick_hook(void);
void nd_rn8615_lptim_tick_hook(void)
{
}

void nd_rn8615_exception_entry(void)
{
    /* No fault-recovery path exists without a supervisor: park so the
     * independent watchdog resets the core. */
    for (;;) {
        __asm volatile("wfi");
    }
}

void nd_rn8615_irq_init(void)
{
    *nd_rn8615_reg8(ND_RN8615_ECLIC_BASE, ND_RN8615_CLIC_CFG) =
        (uint8_t)ND_RN8615_CLIC_NLBITS_3;
}

int nd_rn8615_irq_enable(uint32_t irq, int edge, uint8_t level)
{
    uint8_t attr;

    if (irq >= ND_RN8615_IRQ_COUNT) {
        return -1;
    }
    attr = (uint8_t)(ND_RN8615_CLIC_SHV
                     | (edge ? ND_RN8615_CLIC_TRIG_RISE : 0u));
    *nd_rn8615_reg8(ND_RN8615_ECLIC_BASE, ND_RN8615_CLIC_INTATTR(irq)) = attr;
    *nd_rn8615_reg8(ND_RN8615_ECLIC_BASE, ND_RN8615_CLIC_INTCTL(irq)) = level;
    *nd_rn8615_reg8(ND_RN8615_ECLIC_BASE, ND_RN8615_CLIC_INTIE(irq)) = 1u;
    return 0;
}

void nd_rn8615_irq_disable(uint32_t irq)
{
    if (irq >= ND_RN8615_IRQ_COUNT) {
        return;
    }
    *nd_rn8615_reg8(ND_RN8615_ECLIC_BASE, ND_RN8615_CLIC_INTIE(irq)) = 0u;
    *nd_rn8615_reg8(ND_RN8615_ECLIC_BASE, ND_RN8615_CLIC_INTIP(irq)) = 0u;
}

void nd_rn8615_irq_global_enable(int on)
{
    if (on) {
        __asm volatile("csrs mstatus, %0" : : "r"(0x8u) : "memory");
    } else {
        __asm volatile("csrc mstatus, %0" : : "r"(0x8u) : "memory");
    }
}
