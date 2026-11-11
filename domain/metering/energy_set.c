#include "domain/metering/energy_set.h"

#include <string.h>

static nd_energy_channel_t *channel_for_add(nd_energy_set_t *set,
                                            nd_energy_kind_t kind)
{
    switch (kind) {
    case ND_ENERGY_ACTIVE_IMPORT:
        return &set->active_import;
    case ND_ENERGY_ACTIVE_EXPORT:
        return &set->active_export;
    case ND_ENERGY_REACTIVE_Q1:
        return &set->reactive_q1;
    case ND_ENERGY_REACTIVE_Q2:
        return &set->reactive_q2;
    case ND_ENERGY_REACTIVE_Q3:
        return &set->reactive_q3;
    case ND_ENERGY_REACTIVE_Q4:
        return &set->reactive_q4;
    case ND_ENERGY_APPARENT_IMPORT:
        return &set->apparent_import;
    case ND_ENERGY_APPARENT_EXPORT:
        return &set->apparent_export;
    default:
        return NULL;
    }
}

static const nd_energy_channel_t *channel_for_read(const nd_energy_set_t *set,
                                                   nd_energy_kind_t kind)
{
    switch (kind) {
    case ND_ENERGY_ACTIVE_IMPORT:
        return &set->active_import;
    case ND_ENERGY_ACTIVE_EXPORT:
        return &set->active_export;
    case ND_ENERGY_REACTIVE_Q1:
        return &set->reactive_q1;
    case ND_ENERGY_REACTIVE_Q2:
        return &set->reactive_q2;
    case ND_ENERGY_REACTIVE_Q3:
        return &set->reactive_q3;
    case ND_ENERGY_REACTIVE_Q4:
        return &set->reactive_q4;
    case ND_ENERGY_APPARENT_IMPORT:
        return &set->apparent_import;
    case ND_ENERGY_APPARENT_EXPORT:
        return &set->apparent_export;
    default:
        return NULL;
    }
}

void nd_energy_set_init(nd_energy_set_t *set, uint32_t meter_const)
{
    if (set == NULL) {
        return;
    }
    memset(set, 0, sizeof(*set));
    set->meter_const = meter_const;
}

int nd_energy_set_add_pulses(nd_energy_set_t *set, nd_energy_kind_t kind,
                             uint8_t tariff, uint32_t pulses)
{
    if (set == NULL) {
        return -1;
    }
    nd_energy_channel_t *channel = channel_for_add(set, kind);
    if (channel == NULL) {
        return -1;
    }
    nd_energy_channel_add_pulses(channel, tariff, pulses, set->meter_const);
    return 0;
}

int64_t nd_energy_set_read(const nd_energy_set_t *set, nd_energy_kind_t kind,
                           uint8_t tariff, nd_energy_resolution_t resolution)
{
    if (set == NULL) {
        return 0;
    }
    if (kind == ND_ENERGY_REACTIVE_IMPORT) {
        return nd_energy_channel_read(&set->reactive_q1, tariff,
                                      set->meter_const, resolution)
            + nd_energy_channel_read(&set->reactive_q2, tariff,
                                     set->meter_const, resolution);
    }
    if (kind == ND_ENERGY_REACTIVE_EXPORT) {
        return nd_energy_channel_read(&set->reactive_q3, tariff,
                                      set->meter_const, resolution)
            + nd_energy_channel_read(&set->reactive_q4, tariff,
                                     set->meter_const, resolution);
    }
    if (kind == ND_ENERGY_ACTIVE_COMBINED_SUM) {
        return nd_energy_channel_read(&set->active_import, tariff,
                                      set->meter_const, resolution)
            + nd_energy_channel_read(&set->active_export, tariff,
                                     set->meter_const, resolution);
    }
    if (kind == ND_ENERGY_ACTIVE_COMBINED_NET) {
        return nd_energy_channel_read(&set->active_import, tariff,
                                      set->meter_const, resolution)
            - nd_energy_channel_read(&set->active_export, tariff,
                                     set->meter_const, resolution);
    }
    const nd_energy_channel_t *channel = channel_for_read(set, kind);
    if (channel == NULL) {
        return 0;
    }
    return nd_energy_channel_read(channel, tariff, set->meter_const, resolution);
}
