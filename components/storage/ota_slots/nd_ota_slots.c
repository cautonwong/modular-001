#include "components/storage/ota_slots/nd_ota_slots.h"

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t version;
    uint32_t security_counter;
    uint32_t image_crc32;
    uint8_t state;
} ota_slot_t;

struct nd_ota_slots {
    ota_slot_t slots[ND_OTA_SLOT_COUNT];
    uint8_t active_slot;
    uint8_t confirmed_slot;
    uint8_t test_slot;
    uint8_t max_boot_attempts;
    uint8_t boot_attempts;
    uint32_t confirmed_security_counter;
};

_Static_assert(sizeof(struct nd_ota_slots) <= sizeof(nd_ota_slots_storage_t),
               "ota slots storage too small");
_Static_assert(_Alignof(struct nd_ota_slots) <= _Alignof(nd_ota_slots_storage_t),
               "ota slots storage under-aligned");

static uint32_t ota_crc32(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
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

static void slot_clear(ota_slot_t *slot, uint8_t state)
{
    slot->version = 0u;
    slot->security_counter = 0u;
    slot->image_crc32 = 0u;
    slot->state = state;
}

nd_ota_slots_t *nd_ota_slots_init(nd_ota_slots_storage_t *storage)
{
    struct nd_ota_slots *ctx;
    if (storage == NULL) {
        return NULL;
    }
    ctx = (struct nd_ota_slots *)(void *)storage;
    slot_clear(&ctx->slots[0], ND_OTA_SLOT_CONFIRMED);
    slot_clear(&ctx->slots[1], ND_OTA_SLOT_EMPTY);
    ctx->active_slot = 0u;
    ctx->confirmed_slot = 0u;
    ctx->test_slot = ND_OTA_NO_SLOT;
    ctx->max_boot_attempts = 0u;
    ctx->boot_attempts = 0u;
    ctx->confirmed_security_counter = 0u;
    return ctx;
}

int nd_ota_slots_stage(nd_ota_slots_t *ctx, uint8_t slot, uint32_t version,
                       uint32_t security_counter, uint32_t image_crc32)
{
    ota_slot_t *target;
    if (ctx == NULL || slot >= ND_OTA_SLOT_COUNT || slot == ctx->active_slot
        || security_counter < ctx->confirmed_security_counter) {
        return -1;
    }
    target = &ctx->slots[slot];
    if (target->state == ND_OTA_SLOT_CONFIRMED
        || target->state == ND_OTA_SLOT_PENDING_TEST) {
        return -1;
    }
    target->version = version;
    target->security_counter = security_counter;
    target->image_crc32 = image_crc32;
    target->state = ND_OTA_SLOT_CANDIDATE;
    return 0;
}

int nd_ota_slots_request_test(nd_ota_slots_t *ctx, uint8_t max_boot_attempts)
{
    uint8_t candidate = ND_OTA_NO_SLOT;
    if (ctx == NULL || max_boot_attempts == 0u
        || max_boot_attempts > ND_OTA_MAX_ATTEMPTS_LIMIT) {
        return -1;
    }
    for (uint8_t slot = 0u; slot < ND_OTA_SLOT_COUNT; slot++) {
        if (ctx->slots[slot].state == ND_OTA_SLOT_CANDIDATE) {
            if (candidate != ND_OTA_NO_SLOT) {
                return -1;
            }
            candidate = slot;
        }
    }
    if (candidate == ND_OTA_NO_SLOT || candidate == ctx->active_slot) {
        return -1;
    }
    ctx->slots[candidate].state = ND_OTA_SLOT_PENDING_TEST;
    ctx->test_slot = candidate;
    ctx->max_boot_attempts = max_boot_attempts;
    ctx->boot_attempts = 0u;
    return 0;
}

int nd_ota_slots_boot_select(nd_ota_slots_t *ctx)
{
    if (ctx == NULL) {
        return -1;
    }
    if (ctx->test_slot < ND_OTA_SLOT_COUNT
        && ctx->slots[ctx->test_slot].state == ND_OTA_SLOT_PENDING_TEST) {
        if (ctx->boot_attempts >= ctx->max_boot_attempts) {
            ctx->slots[ctx->test_slot].state = ND_OTA_SLOT_REVERTED;
            ctx->test_slot = ND_OTA_NO_SLOT;
            ctx->active_slot = ctx->confirmed_slot;
            ctx->boot_attempts = 0u;
            ctx->max_boot_attempts = 0u;
            return (int)ctx->active_slot;
        }
        if (ctx->boot_attempts < 255u) {
            ctx->boot_attempts++;
        }
        ctx->active_slot = ctx->test_slot;
        return (int)ctx->active_slot;
    }
    ctx->active_slot = ctx->confirmed_slot;
    return (int)ctx->active_slot;
}

int nd_ota_slots_confirm(nd_ota_slots_t *ctx)
{
    uint8_t test;
    uint8_t old_confirmed;
    if (ctx == NULL || ctx->test_slot >= ND_OTA_SLOT_COUNT
        || ctx->slots[ctx->test_slot].state != ND_OTA_SLOT_PENDING_TEST
        || ctx->active_slot != ctx->test_slot) {
        return -1;
    }
    test = ctx->test_slot;
    old_confirmed = ctx->confirmed_slot;
    ctx->slots[test].state = ND_OTA_SLOT_CONFIRMED;
    if (ctx->slots[test].security_counter
        > ctx->confirmed_security_counter) {
        ctx->confirmed_security_counter =
            ctx->slots[test].security_counter;
    }
    if (old_confirmed != test) {
        slot_clear(&ctx->slots[old_confirmed], ND_OTA_SLOT_EMPTY);
    }
    ctx->confirmed_slot = test;
    ctx->active_slot = test;
    ctx->test_slot = ND_OTA_NO_SLOT;
    ctx->boot_attempts = 0u;
    ctx->max_boot_attempts = 0u;
    return 0;
}

int nd_ota_slots_encode(const nd_ota_slots_t *ctx,
                        uint8_t out[ND_OTA_SLOTS_BYTES])
{
    if (ctx == NULL || out == NULL) {
        return -1;
    }
    for (uint32_t index = 0u; index < ND_OTA_SLOTS_BYTES; index++) {
        out[index] = 0u;
    }
    put_u32_le(out + 0u, ND_OTA_SLOTS_MAGIC);
    put_u16_le(out + 4u, ND_OTA_SLOTS_VERSION);
    out[6] = ctx->active_slot;
    out[7] = ctx->confirmed_slot;
    out[8] = ctx->test_slot;
    out[9] = ctx->max_boot_attempts;
    out[10] = ctx->boot_attempts;
    put_u32_le(out + 12u, ctx->confirmed_security_counter);
    for (uint32_t slot = 0u; slot < ND_OTA_SLOT_COUNT; slot++) {
        uint32_t base = 16u + slot * 13u;
        out[base] = ctx->slots[slot].state;
        put_u32_le(out + base + 1u, ctx->slots[slot].version);
        put_u32_le(out + base + 5u, ctx->slots[slot].security_counter);
        put_u32_le(out + base + 9u, ctx->slots[slot].image_crc32);
    }
    put_u32_le(out + 60u, ota_crc32(out, 60u));
    return 0;
}

nd_ota_slots_t *nd_ota_slots_decode(nd_ota_slots_storage_t *storage,
                                    const uint8_t in[ND_OTA_SLOTS_BYTES])
{
    struct nd_ota_slots *ctx;
    if (storage == NULL || in == NULL
        || get_u32_le(in + 0u) != ND_OTA_SLOTS_MAGIC
        || get_u16_le(in + 4u) != ND_OTA_SLOTS_VERSION
        || ota_crc32(in, 60u) != get_u32_le(in + 60u)) {
        return NULL;
    }
    if (in[6] >= ND_OTA_SLOT_COUNT || in[7] >= ND_OTA_SLOT_COUNT
        || (in[8] != ND_OTA_NO_SLOT && in[8] >= ND_OTA_SLOT_COUNT)
        || in[9] > ND_OTA_MAX_ATTEMPTS_LIMIT) {
        return NULL;
    }
    ctx = (struct nd_ota_slots *)(void *)storage;
    ctx->active_slot = in[6];
    ctx->confirmed_slot = in[7];
    ctx->test_slot = in[8];
    ctx->max_boot_attempts = in[9];
    ctx->boot_attempts = in[10];
    ctx->confirmed_security_counter = get_u32_le(in + 12u);
    for (uint32_t slot = 0u; slot < ND_OTA_SLOT_COUNT; slot++) {
        uint32_t base = 16u + slot * 13u;
        if (in[base] > ND_OTA_SLOT_REVERTED) {
            return NULL;
        }
        ctx->slots[slot].state = in[base];
        ctx->slots[slot].version = get_u32_le(in + base + 1u);
        ctx->slots[slot].security_counter = get_u32_le(in + base + 5u);
        ctx->slots[slot].image_crc32 = get_u32_le(in + base + 9u);
    }
    if (ctx->slots[ctx->confirmed_slot].state != ND_OTA_SLOT_CONFIRMED
        || ctx->test_slot == ctx->confirmed_slot) {
        return NULL;
    }
    if (ctx->test_slot == ND_OTA_NO_SLOT) {
        if (ctx->active_slot != ctx->confirmed_slot
            || ctx->max_boot_attempts != 0u || ctx->boot_attempts != 0u) {
            return NULL;
        }
    } else {
        if (ctx->slots[ctx->test_slot].state != ND_OTA_SLOT_PENDING_TEST
            || ctx->max_boot_attempts == 0u
            || ctx->boot_attempts > ctx->max_boot_attempts
            || ctx->slots[ctx->test_slot].security_counter
               < ctx->confirmed_security_counter
            || (ctx->active_slot != ctx->confirmed_slot
                && ctx->active_slot != ctx->test_slot)) {
            return NULL;
        }
    }
    return ctx;
}

int nd_ota_slots_active_slot(const nd_ota_slots_t *ctx)
{
    return ctx == NULL ? -1 : (int)ctx->active_slot;
}

int nd_ota_slots_confirmed_slot(const nd_ota_slots_t *ctx)
{
    return ctx == NULL ? -1 : (int)ctx->confirmed_slot;
}

int nd_ota_slots_test_slot(const nd_ota_slots_t *ctx)
{
    return ctx == NULL ? -1 : (int)ctx->test_slot;
}

uint32_t nd_ota_slots_confirmed_security_counter(const nd_ota_slots_t *ctx)
{
    return ctx == NULL ? 0u : ctx->confirmed_security_counter;
}

int nd_ota_slots_slot_info(const nd_ota_slots_t *ctx, uint8_t slot,
                           uint32_t *version, uint32_t *security_counter,
                           uint32_t *image_crc32, uint8_t *state)
{
    if (ctx == NULL || slot >= ND_OTA_SLOT_COUNT) {
        return -1;
    }
    if (version != NULL) {
        *version = ctx->slots[slot].version;
    }
    if (security_counter != NULL) {
        *security_counter = ctx->slots[slot].security_counter;
    }
    if (image_crc32 != NULL) {
        *image_crc32 = ctx->slots[slot].image_crc32;
    }
    if (state != NULL) {
        *state = ctx->slots[slot].state;
    }
    return 0;
}
