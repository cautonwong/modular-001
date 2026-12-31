#ifndef ND_TARGET_SENSOR_ENV_MONITOR_BOARD_PINS_H
#define ND_TARGET_SENSOR_ENV_MONITOR_BOARD_PINS_H

#include <stdint.h>

/* STM32U5 environment monitor pin assignment table (board data, no pin logic). */
typedef struct {
    uint8_t i2c_scl_port;
    uint8_t i2c_scl_pin;
    uint8_t i2c_sda_port;
    uint8_t i2c_sda_pin;
    uint8_t ads_alert_port;
    uint8_t ads_alert_pin;
    uint8_t oled_reset_port;
    uint8_t oled_reset_pin;
    uint8_t uart_tx_port;
    uint8_t uart_tx_pin;
} nd_env_board_pins_t;

static const nd_env_board_pins_t nd_env_board_pins = {
    1u, 8u, 1u, 9u, 0u, 5u, 0u, 6u, 2u, 5u
};

#endif
