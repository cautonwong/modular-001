#include "board/board.h"

const char *board_key(void)
{
    return BOARD_KEY;
}

void board_init(void)
{
    /* SYSCTL0 clock gates are opened by nd_rnc406_system_init() on Core0.
     * UART0 is pinned on PF09/PF10 at AF05 (manual 1.5.3, 27.7), but this
     * design-level board leaves the console off because no serial harness
     * exists. JTAG and the ISP strap have reset defaults. */
    nd_rnc406_npu_clock(0);
    nd_rnc406_npu_reset();
}
