#include "components/core/crash_dump/nd_crash_dump.h"

#include <stddef.h>
#include <stdint.h>

uint32_t nd_crash_dump_crc32(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    if (data == NULL) {
        return 0u;
    }
    for (size_t index = 0u; index < len; index++) {
        crc ^= (uint32_t)data[index];
        for (uint32_t bit = 0u; bit < 8u; bit++) {
            if ((crc & 1u) != 0u) {
                crc = (crc >> 1) ^ 0xEDB88320u;
            } else {
                crc >>= 1;
            }
        }
    }
    return crc ^ 0xFFFFFFFFu;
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

int nd_crash_dump_encode(const nd_crash_dump_record_t *rec,
                         uint8_t out[ND_CRASH_DUMP_BYTES])
{
    uint32_t crc;
    if (rec == NULL || out == NULL) {
        return -1;
    }
    put_u32_le(out + 0u, rec->magic);
    put_u16_le(out + 4u, rec->version);
    out[6] = rec->fault_kind;
    out[7] = rec->active_task_id;
    put_u32_le(out + 8u, rec->pc);
    put_u32_le(out + 12u, rec->lr);
    put_u32_le(out + 16u, rec->sp);
    put_u32_le(out + 20u, rec->cfsr);
    put_u32_le(out + 24u, rec->hfsr);
    put_u32_le(out + 28u, rec->queue_high_watermark);
    put_u32_le(out + 32u, rec->uptime_ms);
    put_u32_le(out + 36u, rec->reset_count);
    for (uint32_t index = 0u; index < 20u; index++) {
        out[40u + index] = rec->reserved[index];
    }
    crc = nd_crash_dump_crc32(out, 60u);
    put_u32_le(out + 60u, crc);
    return 0;
}

int nd_crash_dump_decode(const uint8_t in[ND_CRASH_DUMP_BYTES],
                         nd_crash_dump_record_t *out)
{
    uint16_t version;
    uint32_t magic;
    if (in == NULL || out == NULL) {
        return -1;
    }
    magic = get_u32_le(in + 0u);
    version = get_u16_le(in + 4u);
    if (magic != ND_CRASH_DUMP_MAGIC || version != ND_CRASH_DUMP_VERSION) {
        return -1;
    }
    if (nd_crash_dump_crc32(in, 60u) != get_u32_le(in + 60u)) {
        return -1;
    }
    out->magic = magic;
    out->version = version;
    out->fault_kind = in[6];
    out->active_task_id = in[7];
    out->pc = get_u32_le(in + 8u);
    out->lr = get_u32_le(in + 12u);
    out->sp = get_u32_le(in + 16u);
    out->cfsr = get_u32_le(in + 20u);
    out->hfsr = get_u32_le(in + 24u);
    out->queue_high_watermark = get_u32_le(in + 28u);
    out->uptime_ms = get_u32_le(in + 32u);
    out->reset_count = get_u32_le(in + 36u);
    for (uint32_t index = 0u; index < 20u; index++) {
        out->reserved[index] = in[40u + index];
    }
    out->crc32 = get_u32_le(in + 60u);
    return 0;
}
