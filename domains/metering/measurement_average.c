#include "domains/metering/measurement_average.h"
#include "domains/common/calendar.h"

#include <string.h>

struct nd_measurement_average {
    int64_t sum;
    uint32_t count;
    int8_t scaler;
    nd_measurement_unit_t unit;
    uint8_t phase;
    uint8_t status;
};

_Static_assert(sizeof(struct nd_measurement_average)
                   <= ND_MEASUREMENT_AVERAGE_STORAGE_BYTES,
               "nd_measurement_average_storage_t is too small");
_Static_assert(_Alignof(struct nd_measurement_average)
                   <= _Alignof(nd_measurement_average_storage_t),
               "nd_measurement_average_storage_t is under-aligned");

nd_measurement_average_t *nd_measurement_average_init(
    nd_measurement_average_storage_t *storage)
{
    if (storage == NULL) {
        return NULL;
    }
    memset(storage, 0, sizeof(*storage));
    return nd_measurement_average_of(storage);
}

int nd_measurement_average_add(nd_measurement_average_t *average,
                               const nd_measurement_value_t *value)
{
    if (average == NULL || value == NULL) {
        return -1;
    }
    if (average->count != 0
        && (average->scaler != value->scaler || average->unit != value->unit
            || average->phase != value->phase)) {
        return -1;
    }
    average->sum += value->value;
    average->count++;
    average->scaler = value->scaler;
    average->unit = value->unit;
    average->phase = value->phase;
    average->status |= value->status;
    return 0;
}

int nd_measurement_average_value(const nd_measurement_average_t *average,
                                 nd_measurement_value_t *out)
{
    if (average == NULL || out == NULL || average->count == 0) {
        return -1;
    }
    *out = (nd_measurement_value_t){
        .value = ND_DIV_S64_U32(average->sum, average->count),
        .scaler = average->scaler,
        .unit = average->unit,
        .phase = average->phase,
        .status = average->status,
    };
    return 0;
}

int nd_measurement_average_reset(nd_measurement_average_t *average)
{
    if (average == NULL) {
        return -1;
    }
    memset(average, 0, sizeof(*average));
    return 0;
}
