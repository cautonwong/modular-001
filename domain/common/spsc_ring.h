#ifndef ND_DOMAIN_COMMON_SPSC_RING_H
#define ND_DOMAIN_COMMON_SPSC_RING_H

#include <stdint.h>

/* Fixed-capacity single-producer/single-consumer ring. The caller owns a
 * nd_spsc_storage_t; the ring state and its item array live inside it. One
 * producer (normally the ISR) and one consumer (normally the RTC poll loop). */

#define ND_SPSC_CAPACITY_MAX 16u
/* Ring state: two indices, capacity and the item pointer. */
#define ND_SPSC_RING_OVERHEAD 24u
#define ND_SPSC_BYTES(capacity) \
    (ND_SPSC_RING_OVERHEAD + 8u * (capacity))
#define ND_SPSC_STORAGE_SIZE ND_SPSC_BYTES(ND_SPSC_CAPACITY_MAX)

typedef struct {
    uint32_t type;
    uint32_t data;
} nd_spsc_item_t;

typedef union {
    uint64_t align;
    uint8_t bytes[ND_SPSC_STORAGE_SIZE];
} nd_spsc_storage_t;

typedef struct nd_spsc_ring nd_spsc_ring_t;

/* Returns NULL when capacity is zero, not a power of two, above
 * ND_SPSC_CAPACITY_MAX, or when the blob is smaller than ND_SPSC_BYTES(). */
nd_spsc_ring_t *nd_spsc_init_blob(void *blob, uint32_t bytes,
                                  uint32_t capacity);
nd_spsc_ring_t *nd_spsc_init(nd_spsc_storage_t *storage, uint32_t capacity);

/* 0 on success, -1 when full. Safe from the single producer. */
int nd_spsc_push(nd_spsc_ring_t *ring, const nd_spsc_item_t *item);

/* 1 when an item was copied, 0 when empty. Safe from the single consumer. */
int nd_spsc_pop(nd_spsc_ring_t *ring, nd_spsc_item_t *item);

int nd_spsc_empty(const nd_spsc_ring_t *ring);
uint32_t nd_spsc_count(const nd_spsc_ring_t *ring);
uint32_t nd_spsc_capacity(const nd_spsc_ring_t *ring);

#endif
