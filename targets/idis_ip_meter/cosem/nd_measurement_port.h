#ifndef ND_MEASUREMENT_PORT_H
#define ND_MEASUREMENT_PORT_H

#include "domain/metering/measurement.h"

typedef struct {
    void *ctx;
    int (*read)(void *ctx, nd_measure_quantity_t quantity, uint8_t phase,
                nd_measurement_value_t *out);
} nd_measurement_port_t;

#endif
