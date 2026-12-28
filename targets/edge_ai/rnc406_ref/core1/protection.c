#include "protection.h"

#include <stddef.h>

#include "board/board.h"
#include "common/shared_ipc.h"
#include "components/ipc/amp/dualcore.h"

/* Core1 links no RTOS, no AI runtime and no NPU driver. Its only cross-core
 * object is the generated POD mailbox in the shared SRAM bank. */
static struct {
    nd_amp_ipc_t *ipc;
    uint32_t seen;
} s_core1;

int core1_run(void)
{
    if (nd_rnc406_core_id() != (uint32_t)ND_RNC406_CORE1) {
        return -1;
    }
    s_core1.ipc = nd_amp_ipc_attach(&s_shared_ipc);
    if (s_core1.ipc == NULL) {
        return -2;
    }
    if (nd_amp_core1_wait_release(s_core1.ipc, 2000000u) != 1) {
        return -3;
    }
    if (nd_amp_core1_ready(s_core1.ipc) != 0) {
        return -4;
    }
    for (;;) {
        nd_ipc_msg_t message;
        while (nd_amp_core1_recv(s_core1.ipc, &message) == 1) {
            nd_ipc_msg_t ack = {0};
            s_core1.seen++;
            ack.seq = s_core1.seen;
            ack.kind = 2u;
            ack.value = (int32_t)message.seq;
            (void)nd_amp_core1_send(s_core1.ipc, &ack);
        }
        (void)nd_amp_core1_set_idle(
            s_core1.ipc, nd_amp_core1_to_core0_count(s_core1.ipc) == 0u);
        if (nd_amp_core0_gate_requested(s_core1.ipc)) {
            (void)nd_amp_core1_ack_gate(s_core1.ipc);
        }
    }
}

/* IPC component hook: this image is Core1, so a ring push rings Core0. */
void nd_port_ipc_doorbell_ring(void)
{
    nd_rnc406_doorbell(ND_RNC406_CORE0, 1u);
}
