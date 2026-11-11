#ifndef ND_IDIS_IDS_H
#define ND_IDIS_IDS_H

#include "components/protocol/dlms/include/nd_axdr.h"

/* Only the walking-skeleton object. The generator expands this header later. */
static const nd_obis_t ND_OBIS_CLOCK = {0, 0, 1, 0, 0, 255};
static const nd_obis_t ND_OBIS_VOLTAGE_L1 = {1, 0, 32, 7, 0, 255};
static const nd_obis_t ND_OBIS_VOLTAGE_L2 = {1, 0, 52, 7, 0, 255};
static const nd_obis_t ND_OBIS_VOLTAGE_L3 = {1, 0, 72, 7, 0, 255};
static const nd_obis_t ND_OBIS_CURRENT_L1 = {1, 0, 31, 7, 0, 255};
static const nd_obis_t ND_OBIS_CURRENT_L2 = {1, 0, 51, 7, 0, 255};
static const nd_obis_t ND_OBIS_CURRENT_L3 = {1, 0, 71, 7, 0, 255};
static const nd_obis_t ND_OBIS_ACTIVE_POWER_IMPORT = {1, 0, 1, 7, 0, 255};
static const nd_obis_t ND_OBIS_POWER_FACTOR = {1, 0, 13, 7, 0, 255};
static const nd_obis_t ND_OBIS_FREQUENCY = {1, 0, 14, 7, 0, 255};

static inline int nd_obis_eq(const nd_obis_t *left, const nd_obis_t *right)
{
    return left->a == right->a && left->b == right->b && left->c == right->c
        && left->d == right->d && left->e == right->e && left->f == right->f;
}

#endif
