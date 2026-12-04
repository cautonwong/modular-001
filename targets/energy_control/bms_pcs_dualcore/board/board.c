#include "targets/energy_control/bms_pcs_dualcore/board/board.h"

#include "infra/soc/nxp/mcxn947/soc.h"

/* Both images define this symbol at the same shared-SRAM address. Core 0
 * initializes it; Core 1 only attaches. */
__attribute__((section(".shared_ipc_sram"), aligned(ND_AMP_IPC_CACHE_LINE)))
nd_amp_ipc_storage_t board_shared_ipc;

void board_init(void)
{
    /* startup.c already ran nd_mcxn947_system_init(); the board adds pin mux
     * and external rails when a real PCB exists. */
}

uint32_t board_hold_up_ms(void)
{
    return BOARD_HOLDUP_MS;
}

uint32_t board_monotonic_ticks(void)
{
    return nd_mcxn947_lptim_raw();
}

uint32_t board_sample_current_milliamp(uint32_t tick)
{
    uint32_t phase = tick % 1000u;
    return BOARD_SAMPLE_MIN_MA
           + (BOARD_SAMPLE_MAX_MA - BOARD_SAMPLE_MIN_MA) * phase / 999u;
}

int board_core1_power(int on)
{
    /* The minimal SoC package exposes SRAM-domain gating, not the Cortex-M33
     * core power gate. Gate the Core 1 SRAM domain as the observable step;
     * the core-domain SPC write is a HIL item. */
    nd_mcxn947_power_gate(ND_MCXN947_POWER_SRAM1, on != 0);
    return 0;
}

int board_lvd_active(void)
{
    return nd_mcxn947_lvd_triggered();
}

/* No UART driver is in the minimal MCXN947 package; the wire endpoint is a
 * seam the product board fills in. The Modbus codec is still exercised by the
 * host unit test. */
int board_comm_recv(uint8_t *buffer, uint32_t capacity)
{
    (void)buffer;
    (void)capacity;
    return 0;
}

int board_comm_send(const uint8_t *buffer, uint32_t length)
{
    (void)buffer;
    (void)length;
    return 0;
}

/* Hardware mailbox doorbell: SEV wakes the other core from WFE/WFI. The
 * shared indexes are in non-cacheable SRAM, so no cache maintenance is needed
 * here; the hooks stay overridable for cacheable slot buffers. */
void nd_port_ipc_doorbell_ring(void)
{
    __asm volatile("sev" ::: "memory");
}

void nd_port_ipc_dcache_clean(void *address, uint32_t bytes)
{
    (void)address;
    (void)bytes;
}

void nd_port_ipc_dcache_inv(void *address, uint32_t bytes)
{
    (void)address;
    (void)bytes;
}
