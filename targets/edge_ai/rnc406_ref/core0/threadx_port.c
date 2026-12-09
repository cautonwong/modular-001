#include "board/board.h"
#include "infra/soc/renergy/rnc406/soc.h"

void _tx_timer_interrupt(void);

#define TX_TICK_INCREMENT (BOARD_MTIMER_HZ / 100u)

void nd_rnc406_threadx_port_init(void)
{
    nd_rnc406_mtimer_set(nd_rnc406_mtimer_now() + TX_TICK_INCREMENT);
    nd_rnc406_mtimer_irq_enable(1);
}

void nd_rnc406_threadx_trap_handler(uint32_t mcause, uint32_t mepc,
                                    uint32_t mtval)
{
    (void)mtval;
    if ((mcause & 0x80000000u) != 0u) {
        uint32_t cause = mcause & 0x7FFFFFFFu;
        if (cause == ND_RNC406_MCAUSE_MTI) {
            nd_rnc406_mtimer_set(nd_rnc406_mtimer_now() + TX_TICK_INCREMENT);
            _tx_timer_interrupt();
            return;
        }
        if (cause == ND_RNC406_MCAUSE_MSI) {
            nd_rnc406_mtimer_set(nd_rnc406_mtimer_now());
            return;
        }
        if (cause == ND_RNC406_MCAUSE_MEI) {
            for (;;) {
                uint32_t claim = nd_rnc406_irq_claim();
                if (claim == 0u) {
                    break;
                }
                (void)nd_rnc406_irq_dispatch(claim - 1u);
            }
            return;
        }
        return;
    }
    nd_rnc406_exception_hook(mcause, mepc);
}
