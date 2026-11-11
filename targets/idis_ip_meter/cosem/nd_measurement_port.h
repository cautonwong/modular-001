#ifndef ND_MEASUREMENT_PORT_H
#define ND_MEASUREMENT_PORT_H

#include <stdint.h>

typedef enum {
    ND_MEASURE_VOLTAGE,
    ND_MEASURE_CURRENT,
    ND_MEASURE_ACTIVE_POWER,
    ND_MEASURE_REACTIVE_POWER,
    ND_MEASURE_APPARENT_POWER,
    ND_MEASURE_POWER_FACTOR,
    ND_MEASURE_FREQUENCY,
    ND_MEASURE_TOTAL_ACTIVE_POWER
} nd_measure_quantity_t;

typedef struct {
    int64_t value;
    int8_t scaler;
    uint8_t unit;
    uint8_t phase; /* 0 = total, 1..3 = L1..L3 */
    uint8_t status;
} nd_measurement_value_t;

typedef struct {
    void *ctx;
    int (*read)(void *ctx, nd_measure_quantity_t quantity, uint8_t phase,
                nd_measurement_value_t *out);
} nd_measurement_port_t;

#endif
