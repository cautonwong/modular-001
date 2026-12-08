/*
 * Bounded proof for the dual-core AMP SPSC ring: index wrap, full/empty
 * rejection, FIFO order and zero out-of-bounds slot access. The production
 * component is compiled with ND_AMP_NO_ATOMICS (CBMC is single-threaded).
 * The property count is pinned in tools/check_formal.sh and a mutation must
 * break it.
 *
 * The harness keeps one live message: CBMC bit-blasts every 64-byte struct
 * copy, and one slot plus one message keeps the SAT instance small enough for
 * the CI runner while still exploring every index.
 */
#include <stddef.h>
#include <stdint.h>

#include "components/ipc/amp/dualcore.h"

#define CAP ND_AMP_IPC_RING_CAPACITY

static nd_amp_ring_storage_t ring_storage;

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

static void check_full_empty(void)
{
    nd_amp_ring_t *ring = nd_amp_ring_init(&ring_storage);
    nd_ipc_msg_t message;
    uint32_t index;

    __CPROVER_assert(ring != NULL, "ring storage initializes");
    __CPROVER_assert(nd_amp_ring_empty(ring), "a new ring is empty");
    message = make(99u);
    __CPROVER_assert(nd_amp_ring_pop(ring, &message) == 0,
                     "an empty ring rejects pop");

    for (index = 0u; index < CAP; index++) {
        message = make(index);
        __CPROVER_assert(nd_amp_ring_push(ring, &message) == 0,
                         "push succeeds below capacity");
    }
    __CPROVER_assert(nd_amp_ring_count(ring) == CAP, "count is exact");
    __CPROVER_assert(nd_amp_ring_push(ring, &message) == -1,
                     "a full ring rejects the extra push");
    for (index = 0u; index < CAP; index++) {
        __CPROVER_assert(nd_amp_ring_pop(ring, &message) == 1,
                         "pop succeeds for every pushed slot");
        __CPROVER_assert(message.seq == index, "FIFO order is preserved");
        __CPROVER_assert(message.value == (int32_t)index,
                         "message body is preserved");
    }
    __CPROVER_assert(nd_amp_ring_empty(ring), "the drained ring is empty");
}

static void check_wrap(void)
{
    nd_amp_ring_t *ring = nd_amp_ring_init(&ring_storage);
    nd_ipc_msg_t message;
    uint32_t round;

    for (round = 0u; round < 3u; round++) {
        uint32_t index;
        for (index = 0u; index < CAP; index++) {
            message = make(round * CAP + index);
            __CPROVER_assert(nd_amp_ring_push(ring, &message) == 0,
                             "wrap push succeeds");
        }
        for (index = 0u; index < CAP; index++) {
            __CPROVER_assert(nd_amp_ring_pop(ring, &message) == 1,
                             "wrap pop succeeds");
            __CPROVER_assert(message.seq == round * CAP + index,
                             "wrap keeps FIFO order");
        }
    }
}

int main(void)
{
    check_full_empty();
    check_wrap();
    return 0;
}
