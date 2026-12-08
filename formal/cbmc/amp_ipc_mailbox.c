/*
 * Bounded proof for the AMP mailbox boot/power gate: release -> ready ->
 * idle, with both rings empty, is required before Core 0 may gate Core 1.
 * The production component is compiled with ND_AMP_NO_ATOMICS.
 */
#include <stddef.h>
#include <stdint.h>

#include "components/ipc/amp/dualcore.h"

#define CAP ND_AMP_IPC_RING_CAPACITY

static nd_amp_ipc_storage_t ipc_storage;

static nd_ipc_msg_t make(uint32_t value)
{
    nd_ipc_msg_t message;
    message.seq = value;
    message.kind = (uint16_t)(value & 0xFFFFu);
    message.flags = 0u;
    message.value = (int32_t)value;
    message.stamp = value * 2u;
    message.payload[0] = (uint8_t)value;
    message.payload[47] = (uint8_t)(value >> 8);
    return message;
}

static void check_mailbox_gate(void)
{
    nd_amp_ipc_t *ipc;
    nd_ipc_msg_t message;
    uint32_t index;

    ipc = nd_amp_ipc_init(&ipc_storage);
    __CPROVER_assert(ipc != NULL, "primary init succeeds");
    __CPROVER_assert(nd_amp_ipc_attach(&ipc_storage) == ipc,
                     "secondary attach sees the published blob");
    __CPROVER_assert(!nd_amp_core0_can_gate(ipc),
                     "the primary may not gate before release");
    __CPROVER_assert(nd_amp_core1_ready(ipc) == -1,
                     "Core 1 cannot mark ready before release");
    __CPROVER_assert(nd_amp_release_core1(ipc) == 0, "release succeeds");
    __CPROVER_assert(nd_amp_core1_wait_release(ipc, 1u) == 1,
                     "Core 1 observes the release");
    __CPROVER_assert(nd_amp_core1_ready(ipc) == 0, "Core 1 marks ready");

    for (index = 0u; index < CAP; index++) {
        message = make(index);
        __CPROVER_assert(nd_amp_core0_send(ipc, &message) == 0,
                         "mailbox send succeeds");
    }
    __CPROVER_assert(nd_amp_core0_send(ipc, &message) == -1,
                     "mailbox full rejects send");
    __CPROVER_assert(!nd_amp_core0_can_gate(ipc),
                     "a non-empty mailbox forbids gating");
    for (index = 0u; index < CAP; index++) {
        __CPROVER_assert(nd_amp_core1_recv(ipc, &message) == 1,
                         "mailbox receive succeeds");
        __CPROVER_assert(message.seq == index, "mailbox keeps FIFO order");
    }
    __CPROVER_assert(nd_amp_core0_can_gate(ipc) == 0,
                     "Core 1 is not idle yet");
    __CPROVER_assert(nd_amp_core1_set_idle(ipc, 1) == 0, "idle publish");
    __CPROVER_assert(nd_amp_core0_can_gate(ipc) == 1,
                     "ready, idle and empty rings allow gating");
    __CPROVER_assert(nd_amp_core1_set_idle(ipc, 0) == 0, "busy publish");
    __CPROVER_assert(!nd_amp_core0_can_gate(ipc),
                     "a busy Core 1 forbids gating");
}

int main(void)
{
    check_mailbox_gate();
    return 0;
}
