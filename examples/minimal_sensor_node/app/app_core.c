#include "app/app_core.h"

#include <stddef.h>
#include <string.h>

struct nd_minimal_sensor {
    uint32_t count;
    uint32_t last_sample;
    uint8_t initialized;
};

_Static_assert(sizeof(struct nd_minimal_sensor)
                   <= sizeof(nd_minimal_sensor_storage_t),
               "nd_minimal_sensor_storage_t is too small");
_Static_assert(_Alignof(struct nd_minimal_sensor)
                   <= _Alignof(nd_minimal_sensor_storage_t),
               "nd_minimal_sensor_storage_t is under-aligned");

nd_minimal_sensor_t *nd_minimal_sensor_init(
    nd_minimal_sensor_storage_t *storage)
{
    struct nd_minimal_sensor *state;

    if (storage == NULL) {
        return NULL;
    }
    memset(storage, 0, sizeof(*storage));
    state = (struct nd_minimal_sensor *)(void *)storage;
    state->initialized = 1u;
    return state;
}

int nd_minimal_sensor_step(nd_minimal_sensor_t *self, uint32_t sample_value)
{
    struct nd_minimal_sensor *state = (struct nd_minimal_sensor *)self;

    if (state == NULL || state->initialized == 0u) {
        return -1;
    }
    if (sample_value == 0u) {
        return 0;
    }
    if (sample_value > 0xFFFFu) {
        return -1;
    }
    state->last_sample = sample_value;
    state->count++;
    return 0;
}

uint32_t nd_minimal_sensor_count(const nd_minimal_sensor_t *self)
{
    const struct nd_minimal_sensor *state =
        (const struct nd_minimal_sensor *)self;

    return state == NULL ? 0u : state->count;
}
