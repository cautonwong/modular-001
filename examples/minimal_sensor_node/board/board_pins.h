#ifndef ND_MINIMAL_SENSOR_NODE_BOARD_PINS_H
#define ND_MINIMAL_SENSOR_NODE_BOARD_PINS_H

#include <stdint.h>

typedef struct {
    uint8_t sensor_tx;
    uint8_t sensor_rx;
    uint8_t led;
} nd_minimal_sensor_pins_t;

static const nd_minimal_sensor_pins_t nd_minimal_sensor_pins = {
    2u, 3u, 7u
};

#endif
