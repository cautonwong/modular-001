#ifndef ND_TARGET_DRIVE_BLDC_PUMP_BOARD_H
#define ND_TARGET_DRIVE_BLDC_PUMP_BOARD_H

#include <stdint.h>

#include "infra/drivers/drive/pwm_adc_sync/pwm_adc_sync.h"

/* Per-product board state. The composition root owns the storage; the board
 * provides no global state and no RTOS dependency. */
typedef struct {
    nd_pwm_adc_sync_bus_t bus;
    uint16_t pwm_duty[3];
    uint16_t current_ma;
    uint16_t bus_mv;
    uint16_t temp_c;
    uint32_t pwm_updates;
    uint32_t adc_reads;
} nd_bldc_board_state_t;

void nd_bldc_board_init(nd_bldc_board_state_t *state);
void nd_bldc_board_set_inputs(nd_bldc_board_state_t *state,
                              uint16_t current_ma, uint16_t bus_mv,
                              uint16_t temp_c);
const nd_pwm_adc_sync_bus_t *nd_bldc_board_bus(
    const nd_bldc_board_state_t *state);
uint16_t nd_bldc_board_pwm(const nd_bldc_board_state_t *state, uint8_t phase);

#endif
