#ifndef ND_METERING_INPUT_H
#define ND_METERING_INPUT_H

#include <stdint.h>

typedef enum nd_metering_input {
    ND_METERING_INPUT_TEMPERATURE,
    ND_METERING_INPUT_BATTERY
} nd_metering_input_t;

/* Consumer-owned ADC input, cardinality 1: linked directly. */
int nd_metering_input_read(void *ctx, nd_metering_input_t input,
                           int32_t *value);

#endif
