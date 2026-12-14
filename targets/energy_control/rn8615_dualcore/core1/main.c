#include <string.h>

#include "components/ipc/amp/dualcore.h"
#include "targets/energy_control/rn8615_dualcore/board/board.h"
#include "targets/energy_control/rn8615_dualcore/core1/protection.h"

#define BOOT_SPINS 1000000u

/* The composition root owns the protection instance. */
static protection_t protection;

static void fail_safe(void)
{
    /* No shared contract: stay in the watchdog-safe trap rather than run a
     * protection loop with an unknown mailbox. The independent WDT is a
     * board item. */
    for (;;) {
        __asm volatile("wfi");
    }
}

int main(void)
{
    nd_amp_ipc_t *ipc = NULL;
    nd_ipc_msg_t message;
    uint32_t last_report = 0u;
    uint32_t last_kick;
    uint32_t seq = 0u;
    uint32_t spins;

    board_init();
    board_console_write("\r\nrn8615 core1\r\n");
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
    board_console_write("rn8615 core1 ready\r\n");
    last_kick = board_monotonic_ticks();

    for (;;) {
        uint32_t tick;
        uint32_t now;
        int32_t current;
        int events;

        if (nd_rn8615_mailbox_core1_pending() != 0) {
            nd_rn8615_mailbox_core1_ack();
        }
        now = board_monotonic_ticks();
        if ((uint32_t)(now - last_kick) >= 0x3FFu) {
            board_watchdog_kick();
            last_kick = now;
        }
        while (nd_amp_core1_recv(ipc, &message) == 1) {
            if (message.kind == BOARD_IPC_POLICY) {
                protection_set_threshold(&protection, (uint32_t)message.value);
            }
        }
        tick = board_monotonic_ticks();
        current = (int32_t)board_sample_current_milliamp(tick);
        events = protection_step(&protection, tick, current);

        if ((events & PROTECTION_TRIPPED) != 0) {
            memset(&message, 0, sizeof(message));
            message.kind = BOARD_IPC_TRIP;
            message.value = current;
            message.stamp = tick;
            (void)nd_amp_core1_send(ipc, &message);
            last_report = tick;
        }
        if (tick - last_report >= BOARD_SYSTIMER_HZ) {
            memset(&message, 0, sizeof(message));
            message.kind = BOARD_IPC_TELEMETRY;
            message.value = protection_average(&protection);
            message.stamp = tick;
            message.seq = seq++;
            (void)nd_amp_core1_send(ipc, &message);
            last_report = tick;
        }
        /* Pace the protection loop to one sample per SysTimer count (~31 us). */
        while (board_monotonic_ticks() == tick) {
        }
    }
}
