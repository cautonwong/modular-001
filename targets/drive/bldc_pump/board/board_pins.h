#ifndef ND_TARGET_DRIVE_BLDC_PUMP_BOARD_PINS_H
#define ND_TARGET_DRIVE_BLDC_PUMP_BOARD_PINS_H

#include <stdint.h>

/* MCXN947 BLDC pump pin assignment table (board data, no pin logic). */
typedef struct {
    uint8_t pwm_u_port;
    uint8_t pwm_u_pin;
    uint8_t pwm_v_port;
    uint8_t pwm_v_pin;
    uint8_t pwm_w_port;
    uint8_t pwm_w_pin;
    uint8_t adc_current_port;
    uint8_t adc_current_pin;
} nd_bldc_board_pins_t;

static const nd_bldc_board_pins_t nd_bldc_board_pins = {
    0u, 1u, 0u, 2u, 0u, 3u, 1u, 0u
};

#endif
