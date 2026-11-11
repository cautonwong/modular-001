#include "targets/idis_ip_meter/mapper_idis/nd_idis_energy.h"

static int kind_for_group(uint8_t group, nd_energy_kind_t *kind, uint8_t *unit)
{
    switch (group) {
    case 1:
        *kind = ND_ENERGY_ACTIVE_IMPORT;
        *unit = 30; /* kWh */
        return 0;
    case 2:
        *kind = ND_ENERGY_ACTIVE_EXPORT;
        *unit = 30;
        return 0;
    case 3:
        *kind = ND_ENERGY_REACTIVE_IMPORT;
        *unit = 31; /* kvarh */
        return 0;
    case 4:
        *kind = ND_ENERGY_REACTIVE_EXPORT;
        *unit = 31;
        return 0;
    case 5:
        *kind = ND_ENERGY_REACTIVE_Q1;
        *unit = 31;
        return 0;
    case 6:
        *kind = ND_ENERGY_REACTIVE_Q2;
        *unit = 31;
        return 0;
    case 7:
        *kind = ND_ENERGY_REACTIVE_Q3;
        *unit = 31;
        return 0;
    case 8:
        *kind = ND_ENERGY_REACTIVE_Q4;
        *unit = 31;
        return 0;
    case 9:
        *kind = ND_ENERGY_APPARENT_IMPORT;
        *unit = 32; /* kVAh */
        return 0;
    case 10:
        *kind = ND_ENERGY_APPARENT_EXPORT;
        *unit = 32;
        return 0;
    case 15:
        *kind = ND_ENERGY_ACTIVE_COMBINED_SUM;
        *unit = 30;
        return 0;
    case 16:
        *kind = ND_ENERGY_ACTIVE_COMBINED_NET;
        *unit = 30;
        return 0;
    default:
        return -1;
    }
}

int nd_idis_energy_map(const nd_obis_t *ln, nd_idis_energy_map_t *map)
{
    if (ln == NULL || map == NULL || ln->a != 1 || ln->b != 0
        || ln->d != 8 || ln->f != 255 || ln->e > 13) {
        return -1;
    }
    nd_energy_kind_t kind;
    uint8_t unit;
    if (kind_for_group(ln->c, &kind, &unit) != 0) {
        return -1;
    }
    map->kind = kind;
    map->tariff = ln->e;
    map->resolution = ND_ENERGY_RES_1_KWH;
    map->signed_value = ln->c == 16;
    map->unit = unit;
    return 0;
}
