#include "infra/soc/renergy/common/rv32_threadx_frame.h"
#include "infra/soc/renergy/rn8615/soc.h"
#include "infra/soc/renergy/rn8615/rn8615_regs.h"
#include "targets/energy_control/rn8615_dualcore/board/board.h"

void _tx_timer_interrupt(void);

#define MCAUSE_INTERRUPT 0x80000000u
#define MCAUSE_MTI 7u

static void program_next_tick(void)
{
    volatile uint32_t *timer = nd_rn8615_reg32(ND_RN8615_SYSTIMER_BASE,
                                               ND_RN8615_MTIMER_LO);
    volatile uint32_t *cmp = nd_rn8615_reg32(ND_RN8615_SYSTIMER_BASE,
                                             ND_RN8615_MTIMECMP_LO);
    uint32_t high;
    uint32_t low;
    uint64_t next;

    do {
        high = timer[1];
        low = timer[0];
    } while (high != timer[1]);
    next = (((uint64_t)high << 32) | low) + BOARD_TICK_TICKS;
    cmp[1] = 0xFFFFFFFFu;
    cmp[0] = (uint32_t)next;
    cmp[1] = (uint32_t)(next >> 32);
}

void nd_rn8615_threadx_port_init(void)
{
    program_next_tick();
    /* mtvec is a plain trap address in threadx_trap.S, so ID7 must not
     * request hardware vectoring through ECLIC INTATTR.SHV. */
    *nd_rn8615_reg8(ND_RN8615_ECLIC_BASE,
                    ND_RN8615_CLIC_INTATTR(ND_RN8615_IRQ_SYSTIMER)) = 0u;
    *nd_rn8615_reg8(ND_RN8615_ECLIC_BASE,
                    ND_RN8615_CLIC_INTCTL(ND_RN8615_IRQ_SYSTIMER)) =
        ND_RN8615_CLIC_LEVEL_HIGH;
    *nd_rn8615_reg8(ND_RN8615_ECLIC_BASE,
                    ND_RN8615_CLIC_INTIE(ND_RN8615_IRQ_SYSTIMER)) = 1u;
    __asm volatile("csrs mie, %0" : : "r"(0x80u) : "memory");
}

void nd_rn8615_threadx_trap_handler(uint32_t mcause, uint32_t mepc,
                                    uint32_t mtval)
{
    (void)mtval;
    if ((mcause & MCAUSE_INTERRUPT) != 0u) {
        uint32_t cause = mcause & ~MCAUSE_INTERRUPT;

        if (cause == MCAUSE_MTI) {
            program_next_tick();
            _tx_timer_interrupt();
            return;
        }
        /* No other ECLIC source is enabled in this draft; the console and
         * the AMP doorbell poll in task context. */
        return;
    }
    (void)mepc;
    for (;;) {
        __asm volatile("wfi");
    }
}
