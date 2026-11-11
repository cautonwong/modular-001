#ifndef ND_DOMAIN_METERING_ENERGY_SET_H
#define ND_DOMAIN_METERING_ENERGY_SET_H

#include "domain/metering/energy.h"

/*
 * IDIS energy set. Reactive quadrants are stored; import/export are derived
 * sums (Q1+Q2 and Q3+Q4), so the same energy is not persisted twice.
 */
typedef struct {
    nd_energy_channel_t active_import;
    nd_energy_channel_t active_export;
    nd_energy_channel_t reactive_q1;
    nd_energy_channel_t reactive_q2;
    nd_energy_channel_t reactive_q3;
    nd_energy_channel_t reactive_q4;
    nd_energy_channel_t apparent_import;
    nd_energy_channel_t apparent_export;
} nd_energy_set_t;

typedef enum {
    ND_ENERGY_ACTIVE_IMPORT,
    ND_ENERGY_ACTIVE_EXPORT,
    ND_ENERGY_REACTIVE_IMPORT,
    ND_ENERGY_REACTIVE_EXPORT,
    ND_ENERGY_REACTIVE_Q1,
    ND_ENERGY_REACTIVE_Q2,
    ND_ENERGY_REACTIVE_Q3,
    ND_ENERGY_REACTIVE_Q4,
    ND_ENERGY_APPARENT_IMPORT,
    ND_ENERGY_APPARENT_EXPORT
} nd_energy_kind_t;

#endif
