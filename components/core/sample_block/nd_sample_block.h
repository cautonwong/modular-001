#ifndef ND_CORE_SAMPLE_BLOCK_ND_SAMPLE_BLOCK_H
#define ND_CORE_SAMPLE_BLOCK_ND_SAMPLE_BLOCK_H

#include <stddef.h>
#include <stdint.h>

/*
 * Sample-plane / compute-plane handoff descriptor and lock-free SPSC block
 * ring. ISR/DMA hands over this fixed 20-byte POD, never a byte stream and
 * never a host-pointer-sized field, so dual-core AMP peers share the same
 * wire format. No heap and no callback in the descriptor or ring.
 *
 * The ring uses independent free-running producer write_idx and consumer
 * read_idx; used slots are wrap_sub(write_idx, read_idx) and neither side
 * does a shared read-modify-write on the DROP_NEW lock-free path. DROP_OLD
 * reclaims the oldest slot and therefore requires the caller to serialize
 * submit against take in one context or with interrupts disabled.
 */
#define ND_SAMPLE_BLOCK_RING_MAX 16u
#define ND_SAMPLE_BLOCK_DESC_BYTES 20u
#define ND_SAMPLE_BLOCK_STORAGE_BYTES 512u

typedef enum {
    ND_SAMPLE_BLOCK_DROP_NEW = 0,
    ND_SAMPLE_BLOCK_DROP_OLD = 1
} nd_sample_block_policy_t;

typedef struct {
    uint32_t seq;
    uint32_t timestamp_us;
    uint32_t buffer_addr;
    uint16_t sample_count;
    uint16_t sample_rate_hz;
    uint8_t channel_id;
    uint8_t flags;
    uint16_t reserved;
} nd_sample_block_desc_t;

_Static_assert(sizeof(nd_sample_block_desc_t) == 20u,
               "sample block descriptor must stay 20 bytes on 32/64-bit AMP");

typedef struct {
    uint32_t capacity;
    uint32_t current;
    uint32_t high_watermark;
    uint32_t rx;
    uint32_t dropped;
    uint32_t deadline_miss_count;
} nd_sample_block_stats_t;

typedef union {
    uint64_t align;
    uint8_t bytes[ND_SAMPLE_BLOCK_STORAGE_BYTES];
} nd_sample_block_storage_t;

_Static_assert(sizeof(nd_sample_block_storage_t) >= ND_SAMPLE_BLOCK_STORAGE_BYTES,
               "nd_sample_block_storage_t is too small");
_Static_assert(_Alignof(nd_sample_block_storage_t) >= _Alignof(uint64_t),
               "nd_sample_block_storage_t is under-aligned");

typedef struct nd_sample_block_ring nd_sample_block_ring_t;

nd_sample_block_ring_t *nd_sample_block_init(nd_sample_block_storage_t *storage,
                                             uint32_t capacity,
                                             nd_sample_block_policy_t drop_policy);

/* ISR/DMA producer: returns 1 enqueued, 0 rejected by DROP_NEW, -1 invalid. */
int nd_sample_block_isr_submit(nd_sample_block_ring_t *ring,
                               const nd_sample_block_desc_t *desc);

/* Compute consumer: returns 1 copied, 0 empty, -1 invalid. */
int nd_sample_block_consumer_take(nd_sample_block_ring_t *ring,
                                  nd_sample_block_desc_t *out_desc);

int nd_sample_block_stats(const nd_sample_block_ring_t *ring,
                          nd_sample_block_stats_t *out_stats);

/* Fixed little-endian 20-byte POD encode/decode for AMP shared memory/IPC. */
int nd_sample_block_encode_pod(const nd_sample_block_desc_t *desc,
                               uint8_t *out, size_t out_len);
int nd_sample_block_decode_pod(const uint8_t *in, size_t in_len,
                               nd_sample_block_desc_t *desc);

/* Minimal two-method consumer port; the composition root supplies a static
 * table. Port count is capped at 2 and tracked in docs/port-registry.md. */
typedef struct {
    void *ctx;
    int (*submit)(void *ctx, const nd_sample_block_desc_t *desc);
    int (*take)(void *ctx, nd_sample_block_desc_t *out_desc);
} nd_sample_block_port_t;

#endif
