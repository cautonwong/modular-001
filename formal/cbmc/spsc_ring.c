/*
 * Bounded proof for the fixed-capacity SPSC ring: power-of-two capacities up
 * to the public maximum never overwrite an unread slot, never report an item
 * that was not pushed, and preserve FIFO order. The production ring is
 * compiled as a second CBMC input with ND_SPSC_NO_ATOMICS defined; CBMC is
 * single-threaded, so the atomic implementation is covered by the host tests.
 */
#include <stddef.h>
#include <stdint.h>

#include "domains/common/spsc_ring.h"

#define MAX_ITEMS 16u

static nd_spsc_storage_t storage;
static nd_spsc_item_t pushed[MAX_ITEMS];
static nd_spsc_item_t popped[MAX_ITEMS];

static int capacity_valid(uint32_t capacity)
{
    return capacity == 1u || capacity == 2u || capacity == 4u
           || capacity == 8u || capacity == 16u;
}

static void ring_checks(uint32_t capacity)
{
    nd_spsc_ring_t *ring;
    nd_spsc_item_t item;
    uint32_t index;

    __CPROVER_assume(capacity_valid(capacity));
    ring = nd_spsc_init(&storage, capacity);
    __CPROVER_assert(ring != NULL, "a power-of-two capacity is accepted");
    __CPROVER_assert(nd_spsc_empty(ring), "a new ring is empty");

    for (index = 0u; index < capacity; index++) {
        pushed[index].type = index;
        pushed[index].data = index;
        __CPROVER_assert(nd_spsc_push(ring, &pushed[index]) == 0,
                         "push succeeds below capacity");
    }
    __CPROVER_assert(nd_spsc_count(ring) == capacity, "count is exact");
    item.type = 0u;
    item.data = 0u;
    __CPROVER_assert(nd_spsc_push(ring, &item) == -1,
                     "a full ring rejects the extra push");
    __CPROVER_assert(!nd_spsc_empty(ring), "a full ring is not empty");

    for (index = 0u; index < capacity; index++) {
        __CPROVER_assert(nd_spsc_pop(ring, &popped[index]) == 1,
                         "pop succeeds for every pushed item");
        __CPROVER_assert(popped[index].type == pushed[index].type,
                         "pop preserves FIFO type order");
        __CPROVER_assert(popped[index].data == pushed[index].data,
                         "pop preserves FIFO data order");
    }
    __CPROVER_assert(nd_spsc_empty(ring), "the drained ring is empty");
    __CPROVER_assert(nd_spsc_pop(ring, &item) == 0,
                     "an empty ring reports no item");
}

static void wrap_checks(uint32_t capacity)
{
    nd_spsc_ring_t *ring;
    nd_spsc_item_t item;
    uint32_t round;

    __CPROVER_assume(capacity_valid(capacity));
    ring = nd_spsc_init(&storage, capacity);
    __CPROVER_assert(ring != NULL, "wrap ring initialized");
    for (round = 0u; round < 3u; round++) {
        item.type = round;
        item.data = round + 7u;
        __CPROVER_assert(nd_spsc_push(ring, &item) == 0,
                         "wrap push succeeds");
        __CPROVER_assert(nd_spsc_pop(ring, &item) == 1, "wrap pop succeeds");
        __CPROVER_assert(item.type == round, "wrap preserves the item");
    }
}

int main(void)
{
    uint32_t capacity;

    ring_checks(capacity);
    wrap_checks(capacity);
    return 0;
}
