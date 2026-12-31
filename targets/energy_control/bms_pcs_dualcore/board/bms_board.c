#include "targets/energy_control/bms_pcs_dualcore/board/board.h"

#include "infra/soc/nxp/mcxn947/nd_mcxn947_board.h"

/* Both images define this symbol at the same shared-SRAM address. Core 0
 * initializes it; Core 1 only attaches. */
__attribute__((section(".shared_ipc_sram"), aligned(ND_AMP_IPC_CACHE_LINE)))
nd_amp_ipc_storage_t board_shared_ipc;

void board_init(void)
{
    nd_mcxn947_board_init();
}

uint32_t board_hold_up_ms(void)
{
    return BOARD_HOLDUP_MS;
}

uint32_t board_monotonic_ticks(void)
{
    return nd_mcxn947_board_monotonic_ticks();
}

uint32_t board_sample_current_milliamp(uint32_t tick)
{
    return nd_mcxn947_board_sample_current_milliamp(
        tick, BOARD_SAMPLE_MIN_MA, BOARD_SAMPLE_MAX_MA);
}

int board_core1_power(int on)
{
    return nd_mcxn947_board_core1_power(on);
}

int board_lvd_active(void)
{
    return nd_mcxn947_board_lvd_active();
}

int board_comm_recv(uint8_t *buffer, uint32_t capacity)
{
    return nd_mcxn947_board_comm_recv(buffer, capacity);
}

int board_comm_send(const uint8_t *buffer, uint32_t length)
{
    return nd_mcxn947_board_comm_send(buffer, length);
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
