#ifndef ND_DOMAIN_METERING_ENERGY_SET_H
#define ND_DOMAIN_METERING_ENERGY_SET_H

#include "domains/metering/energy.h"

/*
 * Physical energy channels owned by the domain. Derived values such as
 * reactive import/export or active combined totals belong to the mapping
 * layer; they are combinations of these channels.
 */
typedef struct nd_energy_set nd_energy_set_t;

/* The persisted legacy image is the raw 836-byte channel block. */
#define ND_ENERGY_SET_STORAGE_BYTES 836u
typedef union {
    uint8_t bytes[ND_ENERGY_SET_STORAGE_BYTES];
    uint32_t align;
} nd_energy_set_storage_t;

static inline nd_energy_set_t *nd_energy_set_of(nd_energy_set_storage_t *storage)
{
    return (nd_energy_set_t *)(void *)storage;
}

static inline const nd_energy_set_t *
nd_energy_set_of_const(const nd_energy_set_storage_t *storage)
{
    return (const nd_energy_set_t *)(const void *)storage;
}

/* The handle points at its storage box, so a caller holding the opaque
 * pointer can hand it back to init/rebind APIs that take the box. */
static inline nd_energy_set_storage_t *
nd_energy_set_storage_of(nd_energy_set_t *set)
{
    return (nd_energy_set_storage_t *)(void *)set;
}

typedef enum {
    ND_ENERGY_CHANNEL_ACTIVE_IMPORT,
    ND_ENERGY_CHANNEL_ACTIVE_EXPORT,
    ND_ENERGY_CHANNEL_REACTIVE_Q1,
    ND_ENERGY_CHANNEL_REACTIVE_Q2,
    ND_ENERGY_CHANNEL_REACTIVE_Q3,
    ND_ENERGY_CHANNEL_REACTIVE_Q4,
    ND_ENERGY_CHANNEL_APPARENT_IMPORT,
    ND_ENERGY_CHANNEL_APPARENT_EXPORT
} nd_energy_channel_id_t;

nd_energy_set_t *nd_energy_set_init(nd_energy_set_storage_t *storage,
                                    uint32_t meter_const);
int nd_energy_set_add_pulses(nd_energy_set_t *set,
                             nd_energy_channel_id_t channel, uint8_t tariff,
                             uint32_t pulses);
int64_t nd_energy_set_read(const nd_energy_set_t *set,
                           nd_energy_channel_id_t channel, uint8_t tariff,
                           nd_energy_resolution_t resolution);
/* Base unit: 1e-4 kWh. Presentation scaling belongs to the target. */
/* Zero every tariff slot of one physical channel (register reset). */
void nd_energy_set_reset(nd_energy_set_t *set, nd_energy_channel_id_t channel);

int64_t nd_energy_set_read_raw(const nd_energy_set_t *set,
                               nd_energy_channel_id_t channel, uint8_t tariff);

/* Value copy of one physical channel. */
nd_energy_channel_t nd_energy_set_channel(const nd_energy_set_t *set,
                                          nd_energy_channel_id_t channel);
void nd_energy_set_set_channel(nd_energy_set_t *set,
                               nd_energy_channel_id_t channel,
                               const nd_energy_channel_t *value);
uint32_t nd_energy_set_meter_const(const nd_energy_set_t *set);

#endif
