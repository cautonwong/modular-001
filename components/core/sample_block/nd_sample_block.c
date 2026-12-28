#include "components/core/sample_block/nd_sample_block.h"

#include <stddef.h>
#include <stdint.h>

struct nd_sample_block_ring {
    nd_sample_block_desc_t entries[ND_SAMPLE_BLOCK_RING_MAX];
    volatile uint32_t head;
    volatile uint32_t tail;
    uint32_t capacity;
    uint32_t current;
    uint32_t high_watermark;
    uint32_t rx;
    uint32_t dropped;
    uint32_t deadline_miss_count;
    nd_sample_block_policy_t drop_policy;
};

_Static_assert(sizeof(struct nd_sample_block_ring) <= ND_SAMPLE_BLOCK_STORAGE_BYTES,
               "sample block ring exceeds caller storage");
_Static_assert(_Alignof(struct nd_sample_block_ring) <= _Alignof(nd_sample_block_storage_t),
               "sample block storage alignment is too small");

static uint32_t sample_sat_add_u32(uint32_t value, uint32_t delta)
{
    if (delta > UINT32_MAX - value) {
        return UINT32_MAX;
    }
    return value + delta;
}

nd_sample_block_ring_t *nd_sample_block_init(nd_sample_block_storage_t *storage,
                                             uint32_t capacity,
                                             nd_sample_block_policy_t drop_policy)
{
    struct nd_sample_block_ring *ring;
    if (storage == NULL || capacity == 0u
        || capacity > ND_SAMPLE_BLOCK_RING_MAX
        || (drop_policy != ND_SAMPLE_BLOCK_DROP_NEW
            && drop_policy != ND_SAMPLE_BLOCK_DROP_OLD)) {
        return NULL;
    }
    ring = (struct nd_sample_block_ring *)(void *)storage;
    ring->head = 0u;
    ring->tail = 0u;
    ring->capacity = capacity;
    ring->current = 0u;
    ring->high_watermark = 0u;
    ring->rx = 0u;
    ring->dropped = 0u;
    ring->deadline_miss_count = 0u;
    ring->drop_policy = drop_policy;
    for (uint32_t index = 0u; index < ND_SAMPLE_BLOCK_RING_MAX; index++) {
        ring->entries[index].seq = 0u;
        ring->entries[index].timestamp_us = 0u;
        ring->entries[index].buffer_addr = 0u;
        ring->entries[index].sample_count = 0u;
        ring->entries[index].sample_rate_hz = 0u;
        ring->entries[index].channel_id = 0u;
        ring->entries[index].flags = 0u;
        ring->entries[index].reserved = 0u;
    }
    return ring;
}

int nd_sample_block_isr_submit(nd_sample_block_ring_t *ring,
                               const nd_sample_block_desc_t *desc)
{
    if (ring == NULL || desc == NULL || ring->capacity == 0u
        || ring->capacity > ND_SAMPLE_BLOCK_RING_MAX) {
        return -1;
    }
    ring->rx = sample_sat_add_u32(ring->rx, 1u);
    if (ring->current >= ring->capacity) {
        ring->dropped = sample_sat_add_u32(ring->dropped, 1u);
        ring->deadline_miss_count =
            sample_sat_add_u32(ring->deadline_miss_count, 1u);
        if (ring->drop_policy != ND_SAMPLE_BLOCK_DROP_OLD) {
            return 0;
        }
        ring->head = (ring->head + 1u) % ring->capacity;
        ring->current--;
    }
    ring->entries[ring->tail] = *desc;
    ring->tail = (ring->tail + 1u) % ring->capacity;
    ring->current++;
    if (ring->current > ring->high_watermark) {
        ring->high_watermark = ring->current;
    }
    return 1;
}

int nd_sample_block_consumer_take(nd_sample_block_ring_t *ring,
                                  nd_sample_block_desc_t *out_desc)
{
    if (ring == NULL || out_desc == NULL || ring->capacity == 0u
        || ring->current == 0u) {
        return 0;
    }
    *out_desc = ring->entries[ring->head];
    ring->head = (ring->head + 1u) % ring->capacity;
    ring->current--;
    return 1;
}

int nd_sample_block_stats(const nd_sample_block_ring_t *ring,
                          nd_sample_block_stats_t *out_stats)
{
    if (ring == NULL || out_stats == NULL) {
        return -1;
    }
    out_stats->capacity = ring->capacity;
    out_stats->current = ring->current;
    out_stats->high_watermark = ring->high_watermark;
    out_stats->rx = ring->rx;
    out_stats->dropped = ring->dropped;
    out_stats->deadline_miss_count = ring->deadline_miss_count;
    return 0;
}

static void put_u16_le(uint8_t *out, uint16_t value)
{
    out[0] = (uint8_t)(value & 0xFFu);
    out[1] = (uint8_t)((value >> 8) & 0xFFu);
}

static void put_u32_le(uint8_t *out, uint32_t value)
{
    out[0] = (uint8_t)(value & 0xFFu);
    out[1] = (uint8_t)((value >> 8) & 0xFFu);
    out[2] = (uint8_t)((value >> 16) & 0xFFu);
    out[3] = (uint8_t)((value >> 24) & 0xFFu);
}

static uint16_t get_u16_le(const uint8_t *in)
{
    return (uint16_t)((uint16_t)in[0] | ((uint16_t)in[1] << 8));
}

static uint32_t get_u32_le(const uint8_t *in)
{
    return (uint32_t)in[0] | ((uint32_t)in[1] << 8)
           | ((uint32_t)in[2] << 16) | ((uint32_t)in[3] << 24);
}

int nd_sample_block_encode_pod(const nd_sample_block_desc_t *desc,
                               uint8_t *out, size_t out_len)
{
    if (desc == NULL || out == NULL || out_len < ND_SAMPLE_BLOCK_DESC_BYTES) {
        return -1;
    }
    put_u32_le(out + 0u, desc->seq);
    put_u32_le(out + 4u, desc->timestamp_us);
    put_u32_le(out + 8u, desc->buffer_addr);
    put_u16_le(out + 12u, desc->sample_count);
    put_u16_le(out + 14u, desc->sample_rate_hz);
    out[16] = desc->channel_id;
    out[17] = desc->flags;
    put_u16_le(out + 18u, desc->reserved);
    return 0;
}

int nd_sample_block_decode_pod(const uint8_t *in, size_t in_len,
                               nd_sample_block_desc_t *desc)
{
    if (in == NULL || desc == NULL || in_len < ND_SAMPLE_BLOCK_DESC_BYTES) {
        return -1;
    }
    desc->seq = get_u32_le(in + 0u);
    desc->timestamp_us = get_u32_le(in + 4u);
    desc->buffer_addr = get_u32_le(in + 8u);
    desc->sample_count = get_u16_le(in + 12u);
    desc->sample_rate_hz = get_u16_le(in + 14u);
    desc->channel_id = in[16];
    desc->flags = in[17];
    desc->reserved = get_u16_le(in + 18u);
    return 0;
}
