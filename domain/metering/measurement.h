#ifndef ND_DOMAIN_METERING_MEASUREMENT_H
#define ND_DOMAIN_METERING_MEASUREMENT_H

#include <stdint.h>

/*
 * Semantic measurement values. Hardware adapters fill these; COSEM classes
 * only map an OBIS to a quantity/phase and encode the value.
 */

#define ND_MEASURE_PHASE_TOTAL 0
#define ND_MEASURE_PHASE_L1 1
#define ND_MEASURE_PHASE_L2 2
#define ND_MEASURE_PHASE_L3 3

typedef struct {
    int64_t value;
    int8_t scaler;
    uint8_t unit;
    uint8_t phase;
    uint8_t status;
} nd_measurement_value_t;

#endif
