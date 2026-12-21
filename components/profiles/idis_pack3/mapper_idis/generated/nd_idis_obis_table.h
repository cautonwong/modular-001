/* Native C11 IDIS Pack3 canonical OBIS table (X-macro sourced). */

#ifndef ND_IDIS_OBIS_TABLE_H
#define ND_IDIS_OBIS_TABLE_H

#include <stdint.h>

#include "components/profiles/idis_pack3/mapper_idis/nd_idis_obis_def.h"

#define ND_IDIS_OBIS_COUNT 245u

#define ND_IDIS_OBIS_KEY(name, a, b, c, d, e, f) { a, b, c, d, e, f },
static const uint8_t nd_idis_obis_keys[ND_IDIS_OBIS_COUNT][6] = {
    ND_IDIS_OBIS_LIST(ND_IDIS_OBIS_KEY)
};
#undef ND_IDIS_OBIS_KEY

static int nd_idis_obis_cmp(const uint8_t *a, const uint8_t *b)
{
    for (uint8_t i = 0; i < 6; i++) {
        if (a[i] != b[i]) {
            return a[i] < b[i] ? -1 : 1;
        }
    }
    return 0;
}

static int nd_idis_obis_supported(const uint8_t obis[6])
{
    uint16_t low = 0;
    uint16_t high = ND_IDIS_OBIS_COUNT;
    while (low < high) {
        uint16_t mid = (uint16_t)((low + high) / 2);
        if (nd_idis_obis_cmp(nd_idis_obis_keys[mid], obis) < 0) {
            low = (uint16_t)(mid + 1);
        } else {
            high = mid;
        }
    }
    return low < ND_IDIS_OBIS_COUNT
        && nd_idis_obis_cmp(nd_idis_obis_keys[low], obis) == 0;
}

#endif
