#ifndef ND_INFRA_SOC_NXP_MCXN947_BOARD_H
#define ND_INFRA_SOC_NXP_MCXN947_BOARD_H

#include <stdint.h>

#include "infra/soc/nxp/mcxn947/soc.h"

/* Shared MCXN947 board/SoC helper primitives for the minimal SoC package.
 * Products keep only their memory-map macros and product-named thin board
 * source; these helpers stay header-inline so each target compiles the exact
 * same implementation without growing ROM or adding cross-target glue. */

static inline void nd_mcxn947_board_init(void)
{
    /* startup.c already ran nd_mcxn947_system_init(); a real PCB adds pin mux
     * and external rails in its product board. */
}

static inline uint32_t nd_mcxn947_board_monotonic_ticks(void)
{
    return nd_mcxn947_lptim_raw();
}

static inline uint32_t nd_mcxn947_board_sample_current_milliamp(
    uint32_t tick, uint32_t min_ma, uint32_t max_ma)
{
    uint32_t phase = tick % 1000u;

    return min_ma + (max_ma - min_ma) * phase / 999u;
}

static inline int nd_mcxn947_board_core1_power(int on)
{
    /* The minimal SoC package exposes SRAM-domain gating, not the Cortex-M33
     * core power gate. Gate the Core 1 SRAM domain as the observable step;
     * the core-domain SPC write is a HIL item. */
    nd_mcxn947_power_gate(ND_MCXN947_POWER_SRAM1, on != 0);
    return 0;
}

static inline int nd_mcxn947_board_lvd_active(void)
{
    return nd_mcxn947_lvd_triggered();
}

/* No UART driver is in the minimal MCXN947 package; the wire endpoint is a
 * seam the product board fills in. The Modbus codec is still exercised by the
 * host unit test. */
static inline int nd_mcxn947_board_comm_recv(uint8_t *buffer, uint32_t capacity)
{
    (void)buffer;
    (void)capacity;
    return 0;
}

static inline int nd_mcxn947_board_comm_send(const uint8_t *buffer,
                                             uint32_t length)
{
    (void)buffer;
    (void)length;
    return 0;
}

#endif
