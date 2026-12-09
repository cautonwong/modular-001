#include "board/board.h"

const char *board_key(void)
{
    return BOARD_KEY;
}

void board_init(void)
{
    /* SYSCTL0 clock gates are opened by nd_rnc406_system_init() on Core0.
     * Pin muxing for UART0 is deferred until the vendor pin-mux matrix is
     * available (G-RNC-049); the rest of the reference board needs no
     * active pin programming (JTAG and ISP strap have reset defaults). */
    nd_rnc406_npu_clock(0);
    nd_rnc406_npu_reset();
}
