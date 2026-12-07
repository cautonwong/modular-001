#include <stdint.h>

#include "components/ipc/amp/dualcore.h"
#include "targets/energy_control/bms_pcs_dualcore/board/board.h"
#include "targets/energy_control/bms_pcs_dualcore/core1/protection.h"

#define BOOT_SPINS 1000000u

static void fail_safe(void)
{
    /* No shared contract: stay in the watchdog-safe trap rather than run a
     * protection loop with an unknown mailbox. HIL wires the independent WDT. */
    for (;;) {
        __asm volatile("wfi");
    }
}

int main(void)
{
    nd_amp_ipc_t *ipc = NULL;
    nd_ipc_msg_t message;
    protection_t protection;
    uint32_t last_report = 0u;
    uint32_t seq = 0u;
    uint32_t spins;

    board_init();
    for (spins = 0u; spins < BOOT_SPINS && ipc == NULL; spins++) {
        ipc = nd_amp_ipc_attach(&board_shared_ipc);
    }
    if (ipc == NULL) {
        fail_safe();
    }
    if (nd_amp_core1_wait_release(ipc, BOOT_SPINS) != 1) {
        fail_safe();
    }
    protection_init(&protection, BOARD_DEFAULT_TRIP_MA);
    if (nd_amp_core1_ready(ipc) != 0) {
        fail_safe();
    }

    for (;;) {
        uint32_t tick;
        int32_t current;
        int events;

        if (nd_amp_core0_gate_requested(ipc)) {
            /* Drain the policy ring so the primary sees an empty mailbox,
             * then park before Core 0 removes the domain power. SEV from the
             * doorbell wakes WFI after the gate is released. */
            while (nd_amp_core1_recv(ipc, &message) == 1) {
                if (message.kind == BOARD_IPC_POLICY) {
                    protection_set_threshold(&protection,
                                             (uint32_t)message.value);
                }
            }
            (void)nd_amp_core1_set_idle(ipc, 1);
            while (nd_amp_core0_gate_requested(ipc)) {
                __asm volatile("wfi");
            }
            (void)nd_amp_core1_set_idle(ipc, protection.tripped == 0u);
            continue;
        }
        tick = board_monotonic_ticks();
        current = (int32_t)board_sample_current_milliamp(tick);
        while (nd_amp_core1_recv(ipc, &message) == 1) {
            if (message.kind == BOARD_IPC_POLICY) {
                protection_set_threshold(&protection, (uint32_t)message.value);
            }
        }
        events = protection_step(&protection, tick, current);
        (void)nd_amp_core1_set_idle(ipc, protection.tripped == 0u);

        if ((events & PROTECTION_TRIPPED) != 0) {
            message = (nd_ipc_msg_t){0};
            message.kind = BOARD_IPC_TRIP;
            message.value = current;
            message.stamp = tick;
            (void)nd_amp_core1_send(ipc, &message);
            last_report = tick;
        }
        if (tick - last_report >= BOARD_TICK_HZ) {
            message = (nd_ipc_msg_t){0};
            message.kind = BOARD_IPC_TELEMETRY;
            message.value = current;
            message.stamp = tick;
            message.seq = seq++;
            (void)nd_amp_core1_send(ipc, &message);
            last_report = tick;
        }
        /* Pace the protection loop to one sample per LPTMR tick (~31 us). */
        while (board_monotonic_ticks() == tick) {
        }
    }
}
