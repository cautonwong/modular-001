/*
 * Bounded proof for the GET block transfer state machine: a symbolic total
 * and six symbolic next requests never serve an out-of-order or repeated
 * block, never pass the last block, and keep the consumer view identical on
 * every rejection. The production machine is compiled as a second CBMC
 * input.
 */
#include <stdint.h>

#include "components/services/block_transfer/include/block_transfer.h"

static nd_bt_storage_t storage;

static void same_view(const nd_bt_view_t *left, const nd_bt_view_t *right)
{
    __CPROVER_assert(left->active == right->active,
                     "a rejected next keeps active");
    __CPROVER_assert(left->total_blocks == right->total_blocks,
                     "a rejected next keeps total_blocks");
    __CPROVER_assert(left->next_block == right->next_block,
                     "a rejected next keeps next_block");
}

int main(void)
{
    nd_bt_t *bt = nd_bt_of(&storage);
    nd_bt_view_t before;
    nd_bt_view_t after;
    uint16_t total;
    uint8_t is_last;
    nd_bt_result_t result;
    unsigned step;

    nd_bt_init(bt);
    nd_bt_view(bt, &after);
    __CPROVER_assert(after.active == 0u, "init is idle");
    __CPROVER_assert(after.total_blocks == 0u, "init has no total");
    __CPROVER_assert(after.next_block == 1u, "init starts at block one");

    __CPROVER_assume(total >= 1u && total <= 4u);
    __CPROVER_assert(nd_bt_start(bt, 0u) == -1, "start rejects zero blocks");
    nd_bt_view(bt, &before);
    __CPROVER_assert(before.active == 0u, "a rejected start keeps idle");
    __CPROVER_assert(before.next_block == 1u,
                     "a rejected start keeps the next block");

    __CPROVER_assert(nd_bt_start(bt, total) == 0, "start accepts a total");
    nd_bt_view(bt, &after);
    __CPROVER_assert(after.active == 1u, "start opens the transfer");
    __CPROVER_assert(after.total_blocks == total, "start stores the total");
    __CPROVER_assert(after.next_block == 1u, "start begins at block one");

    for (step = 0u; step < 6u; step++) {
        uint16_t block_no;

        nd_bt_view(bt, &before);
        is_last = 0x5Au;
        result = nd_bt_next(bt, block_no, &is_last);
        nd_bt_view(bt, &after);
        __CPROVER_assert(after.total_blocks == total,
                         "next never changes the total");
        __CPROVER_assert(after.next_block >= 1u, "next stays in range");
        __CPROVER_assert(after.next_block <= total + 1u,
                         "next never passes the last block");
        __CPROVER_assert(
            !(after.active && after.next_block > after.total_blocks),
            "an active transfer still has work");
        if (result == ND_BT_OK) {
            __CPROVER_assert(before.active != 0u, "only an active transfer accepts");
            __CPROVER_assert(block_no == before.next_block,
                             "only the expected block is accepted");
            __CPROVER_assert(after.next_block == before.next_block + 1u,
                             "an accepted block advances the cursor once");
            __CPROVER_assert(after.active == (block_no < total ? 1u : 0u),
                             "the last block closes the transfer");
            __CPROVER_assert(is_last == (after.active ? 0u : 1u),
                             "is_last matches the closed transfer");
        } else {
            __CPROVER_assert(result == ND_BT_REJECT,
                             "the result is OK or REJECT");
            __CPROVER_assert(is_last == 0x5Au,
                             "a rejection leaves is_last alone");
            same_view(&before, &after);
        }
    }
    return 0;
}
