#include "domains/common/brownout_delta.h"

#define ND_CRC32_POLY 0xEDB88320u

static uint32_t crc32_byte(uint32_t crc, uint8_t byte)
{
    uint8_t bit;

    crc ^= byte;
    for (bit = 0u; bit < 8u; bit++) {
        crc = (crc & 1u) != 0u ? (crc >> 1) ^ ND_CRC32_POLY : crc >> 1;
    }
    return crc;
}

static uint32_t delta_crc(const nd_brownout_delta_t *delta)
{
    const uint8_t *bytes = (const uint8_t *)delta;
    uint32_t crc = 0xFFFFFFFFu;
    size_t index;

    for (index = 0u; index < offsetof(nd_brownout_delta_t, crc32); index++) {
        crc = crc32_byte(crc, bytes[index]);
    }
    return ~crc;
}

void nd_brownout_delta_init(nd_brownout_delta_t *delta)
{
    uint8_t *bytes = (uint8_t *)delta;
    size_t index;

    if (delta == NULL) {
        return;
    }
    for (index = 0u; index < sizeof(*delta); index++) {
        bytes[index] = 0u;
    }
}

void nd_brownout_delta_seal(nd_brownout_delta_t *delta)
{
    if (delta == NULL) {
        return;
    }
    delta->magic = ND_BROWNOUT_DELTA_MAGIC;
    delta->version = ND_BROWNOUT_DELTA_VERSION;
    delta->layout_flags = 0u;
    delta->crc32 = delta_crc(delta);
}

int nd_brownout_delta_valid(const nd_brownout_delta_t *delta)
{
    if (delta == NULL) {
        return 0;
    }
    return delta->magic == ND_BROWNOUT_DELTA_MAGIC
           && delta->version == ND_BROWNOUT_DELTA_VERSION
           && delta->crc32 == delta_crc(delta);
}

int nd_brownout_delta_decode(const void *bytes, size_t length,
                             nd_brownout_delta_t *out)
{
    const uint8_t *source = (const uint8_t *)bytes;
    uint8_t *target = (uint8_t *)out;
    size_t index;

    if (bytes == NULL || out == NULL
        || length != (size_t)ND_BROWNOUT_DELTA_BYTES) {
        return -1;
    }
    for (index = 0u; index < ND_BROWNOUT_DELTA_BYTES; index++) {
        target[index] = source[index];
    }
    return nd_brownout_delta_valid(out) ? 0 : -1;
}

const nd_brownout_delta_t *nd_brownout_delta_newest(
    const nd_brownout_delta_t *first, const nd_brownout_delta_t *second)
{
    int first_valid = nd_brownout_delta_valid(first);
    int second_valid = nd_brownout_delta_valid(second);

    if (!first_valid) {
        return second_valid ? second : NULL;
    }
    if (!second_valid) {
        return first;
    }
    if (first == second) {
        return first;
    }
    /* Unsigned difference, interpreted as a wrap-safe signed distance
     * without a narrowing cast: bit 31 set means first is older. */
    return ((first->gen_seq - second->gen_seq) & 0x80000000u) == 0u ? first
                                                                     : second;
}

uint32_t nd_brownout_delta_write_ms(uint32_t page_write_ms,
                                    uint32_t page_bytes)
{
    if (page_bytes == 0u) {
        return 0u;
    }
    return ND_BROWNOUT_MAX_WRITE_MS(page_write_ms, page_bytes);
}

void nd_brownout_delta_set_base_generation(nd_brownout_delta_t *delta,
                                           uint32_t generation)
{
    if (delta == NULL) {
        return;
    }
    delta->tail_rsv[0] = (uint8_t)generation;
    delta->tail_rsv[1] = (uint8_t)(generation >> 8);
    delta->tail_rsv[2] = (uint8_t)(generation >> 16);
    delta->tail_rsv[3] = (uint8_t)(generation >> 24);
}

uint32_t nd_brownout_delta_base_generation(const nd_brownout_delta_t *delta)
{
    if (delta == NULL) {
        return 0u;
    }
    return (uint32_t)delta->tail_rsv[0]
           | ((uint32_t)delta->tail_rsv[1] << 8)
           | ((uint32_t)delta->tail_rsv[2] << 16)
           | ((uint32_t)delta->tail_rsv[3] << 24);
}

uint16_t nd_brownout_delta_count_add(uint16_t current, uint32_t add)
{
    if (add >= 0xFFFFu - (uint32_t)current) {
        return 0xFFFFu;
    }
    return (uint16_t)((uint32_t)current + add);
}

int nd_brownout_delta_count_slot(nd_brownout_delta_t *delta, uint8_t direction,
                                 uint8_t slot, uint32_t count)
{
    uint16_t *target;

    if (delta == NULL || slot >= ND_BROWNOUT_PULSE_SLOTS) {
        return 0;
    }
    target = direction != 0u ? &delta->rev_pulses[slot]
                             : &delta->fwd_pulses[slot];
    *target = nd_brownout_delta_count_add(*target, count);
    return 1;
}

int nd_brownout_delta_count_pulse(nd_brownout_delta_t *delta,
                                  uint8_t direction, uint8_t tariff,
                                  uint32_t count)
{
    if (tariff == 0u || tariff >= ND_BROWNOUT_PULSE_SLOTS) {
        tariff = 1u;
    }
    return nd_brownout_delta_count_slot(delta, direction, tariff, count);
}

void nd_brownout_delta_merge_lanes(
    nd_brownout_delta_t *delta,
    const uint32_t counts[ND_BROWNOUT_DELTA_PULSE_LANES])
{
    if (delta == NULL || counts == NULL) {
        return;
    }
    for (uint8_t lane = 0u; lane < ND_BROWNOUT_DELTA_PULSE_LANES; lane++) {
        uint8_t tariff = (uint8_t)(lane / 2u + 1u);
        uint8_t direction = (uint8_t)(lane % 2u);

        if (tariff >= ND_BROWNOUT_PULSE_SLOTS) {
            continue;
        }
        (void)nd_brownout_delta_count_slot(delta, direction, tariff,
                                           counts[lane]);
    }
}
