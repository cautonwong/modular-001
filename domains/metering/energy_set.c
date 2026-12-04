#include "domains/metering/energy_set.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

struct nd_energy_set {
    nd_energy_channel_t active_import;
    nd_energy_channel_t active_export;
    nd_energy_channel_t reactive_q1;
    nd_energy_channel_t reactive_q2;
    nd_energy_channel_t reactive_q3;
    nd_energy_channel_t reactive_q4;
    nd_energy_channel_t apparent_import;
    nd_energy_channel_t apparent_export;
    uint32_t meter_const; /* pulses per kWh, same convention as energy.h */
};

_Static_assert(sizeof(struct nd_energy_set) <= ND_ENERGY_SET_STORAGE_BYTES,
               "nd_energy_set_storage_t is too small");
_Static_assert(_Alignof(struct nd_energy_set)
                   <= _Alignof(nd_energy_set_storage_t),
               "nd_energy_set_storage_t is under-aligned");

/* The channel members share one type and layout, so an offset is the whole
 * mapping. One table serves both the writable and the read-only callers. */
_Static_assert(offsetof(nd_energy_set_t, meter_const)
                   == 8 * sizeof(nd_energy_channel_t),
               "energy channels must stay one contiguous equally sized block");
static size_t channel_offset(nd_energy_channel_id_t channel)
{
    switch (channel) {
    case ND_ENERGY_CHANNEL_ACTIVE_IMPORT:
        return offsetof(nd_energy_set_t, active_import);
    case ND_ENERGY_CHANNEL_ACTIVE_EXPORT:
        return offsetof(nd_energy_set_t, active_export);
    case ND_ENERGY_CHANNEL_REACTIVE_Q1:
        return offsetof(nd_energy_set_t, reactive_q1);
    case ND_ENERGY_CHANNEL_REACTIVE_Q2:
        return offsetof(nd_energy_set_t, reactive_q2);
    case ND_ENERGY_CHANNEL_REACTIVE_Q3:
        return offsetof(nd_energy_set_t, reactive_q3);
    case ND_ENERGY_CHANNEL_REACTIVE_Q4:
        return offsetof(nd_energy_set_t, reactive_q4);
    case ND_ENERGY_CHANNEL_APPARENT_IMPORT:
        return offsetof(nd_energy_set_t, apparent_import);
    case ND_ENERGY_CHANNEL_APPARENT_EXPORT:
        return offsetof(nd_energy_set_t, apparent_export);
    default:
        return SIZE_MAX;
    }
}

nd_energy_set_t *nd_energy_set_init(nd_energy_set_storage_t *storage,
                                    uint32_t meter_const)
{
    if (storage == NULL) {
        return NULL;
    }
    memset(storage, 0, sizeof(*storage));
    nd_energy_set_t *set = nd_energy_set_of(storage);
    set->meter_const = meter_const;
    return set;
}

int nd_energy_set_add_pulses(nd_energy_set_t *set,
                             nd_energy_channel_id_t channel, uint8_t tariff,
                             uint32_t pulses)
{
    if (set == NULL) {
        return -1;
    }
    size_t offset = channel_offset(channel);
    if (offset == SIZE_MAX) {
        return -1;
    }
    nd_energy_channel_t *target =
        (nd_energy_channel_t *)((uint8_t *)set + offset);
    nd_energy_channel_add_pulses(target, tariff, pulses, set->meter_const);
    return 0;
}

int64_t nd_energy_set_read(const nd_energy_set_t *set,
                           nd_energy_channel_id_t channel, uint8_t tariff,
                           nd_energy_resolution_t resolution)
{
    if (set == NULL) {
        return 0;
    }
    size_t offset = channel_offset(channel);
    if (offset == SIZE_MAX) {
        return 0;
    }
    const nd_energy_channel_t *target =
        (const nd_energy_channel_t *)((const uint8_t *)set + offset);
    return nd_energy_channel_read(target, tariff, set->meter_const, resolution);
}

void nd_energy_set_reset(nd_energy_set_t *set, nd_energy_channel_id_t channel)
{
    if (set == NULL) {
        return;
    }
    switch (channel) {
    case ND_ENERGY_CHANNEL_ACTIVE_IMPORT:
        memset(&set->active_import, 0, sizeof(set->active_import));
        break;
    case ND_ENERGY_CHANNEL_ACTIVE_EXPORT:
        memset(&set->active_export, 0, sizeof(set->active_export));
        break;
    case ND_ENERGY_CHANNEL_REACTIVE_Q1:
        memset(&set->reactive_q1, 0, sizeof(set->reactive_q1));
        break;
    case ND_ENERGY_CHANNEL_REACTIVE_Q2:
        memset(&set->reactive_q2, 0, sizeof(set->reactive_q2));
        break;
    case ND_ENERGY_CHANNEL_REACTIVE_Q3:
        memset(&set->reactive_q3, 0, sizeof(set->reactive_q3));
        break;
    case ND_ENERGY_CHANNEL_REACTIVE_Q4:
        memset(&set->reactive_q4, 0, sizeof(set->reactive_q4));
        break;
    case ND_ENERGY_CHANNEL_APPARENT_IMPORT:
        memset(&set->apparent_import, 0, sizeof(set->apparent_import));
        break;
    case ND_ENERGY_CHANNEL_APPARENT_EXPORT:
        memset(&set->apparent_export, 0, sizeof(set->apparent_export));
        break;
    default:
        break;
    }
}

int64_t nd_energy_set_read_raw(const nd_energy_set_t *set,
                               nd_energy_channel_id_t channel,
                               uint8_t tariff)
{
    if (set == NULL) {
        return 0;
    }
    size_t offset = channel_offset(channel);
    if (offset == SIZE_MAX) {
        return 0;
    }
    const nd_energy_channel_t *target =
        (const nd_energy_channel_t *)((const uint8_t *)set + offset);
    return nd_energy_channel_read_raw(target, tariff, set->meter_const);
}

nd_energy_channel_t nd_energy_set_channel(const nd_energy_set_t *set,
                                          nd_energy_channel_id_t channel)
{
    nd_energy_channel_t empty = {0};
    if (set == NULL) {
        return empty;
    }
    size_t offset = channel_offset(channel);
    if (offset == SIZE_MAX) {
        return empty;
    }
    return *(const nd_energy_channel_t *)((const uint8_t *)set + offset);
}

uint32_t nd_energy_set_meter_const(const nd_energy_set_t *set)
{
    return set == NULL ? 0 : set->meter_const;
}

void nd_energy_set_set_channel(nd_energy_set_t *set,
                               nd_energy_channel_id_t channel,
                               const nd_energy_channel_t *value)
{
    if (set == NULL || value == NULL) {
        return;
    }
    size_t offset = channel_offset(channel);
    if (offset == SIZE_MAX) {
        return;
    }
    *(nd_energy_channel_t *)((uint8_t *)set + offset) = *value;
}
