#ifndef ND_IDIS_ENERGY_H
#define ND_IDIS_ENERGY_H

#include "components/protocol/dlms/include/nd_axdr.h"
#include "domain/metering/energy_set.h"

typedef struct {
    nd_energy_kind_t kind;
    uint8_t tariff;
    nd_energy_resolution_t resolution;
    uint8_t signed_value;
    uint8_t unit;
} nd_idis_energy_map_t;

int nd_idis_energy_map(const nd_obis_t *ln, nd_idis_energy_map_t *map);

#endif
