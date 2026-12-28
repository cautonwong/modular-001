#ifndef ND_MINIMAL_SENSOR_APP_CORE_H
#define ND_MINIMAL_SENSOR_APP_CORE_H

#include <stdint.h>

#define ND_MINIMAL_SENSOR_STORAGE_BYTES 32u

typedef union {
    uint64_t align;
    uint8_t bytes[ND_MINIMAL_SENSOR_STORAGE_BYTES];
} nd_minimal_sensor_storage_t;

typedef struct nd_minimal_sensor nd_minimal_sensor_t;

nd_minimal_sensor_t *nd_minimal_sensor_init(
    nd_minimal_sensor_storage_t *storage);
int nd_minimal_sensor_step(nd_minimal_sensor_t *self, uint32_t sample_value);
uint32_t nd_minimal_sensor_count(const nd_minimal_sensor_t *self);

#endif
