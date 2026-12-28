#include <assert.h>
#include <stddef.h>

#include "app/app_core.h"

int main(void)
{
    nd_minimal_sensor_storage_t storage;
    nd_minimal_sensor_t *sensor;

    assert(nd_minimal_sensor_init(NULL) == NULL);
    sensor = nd_minimal_sensor_init(&storage);
    assert(sensor != NULL);
    assert(nd_minimal_sensor_count(sensor) == 0u);
    assert(nd_minimal_sensor_step(sensor, 100u) == 0);
    assert(nd_minimal_sensor_count(sensor) == 1u);
    assert(nd_minimal_sensor_step(sensor, 0u) == 0);
    assert(nd_minimal_sensor_count(sensor) == 1u);
    assert(nd_minimal_sensor_step(sensor, 0x10000u) == -1);
    assert(nd_minimal_sensor_count(sensor) == 1u);
    assert(nd_minimal_sensor_step(NULL, 1u) == -1);
    assert(nd_minimal_sensor_count(NULL) == 0u);
    return 0;
}
