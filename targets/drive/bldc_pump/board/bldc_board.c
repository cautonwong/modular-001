#include "targets/drive/bldc_pump/board/bldc_board.h"

#include <stddef.h>
#include <string.h>

#include "components/core/rt_timing/nd_cycle_counter.h"
#include "targets/drive/bldc_pump/board/board_pins.h"
#include "targets/drive/bldc_pump/board/board_resources.h"

static int board_write_pwm(void *ctx, uint16_t duty_u, uint16_t duty_v,
                           uint16_t duty_w)
{
    nd_bldc_board_state_t *state = ctx;
    if (state == NULL || duty_u > ND_PWM_ADC_SYNC_MAX_DUTY
        || duty_v > ND_PWM_ADC_SYNC_MAX_DUTY
        || duty_w > ND_PWM_ADC_SYNC_MAX_DUTY) {
        return -1;
    }
    state->pwm_duty[0] = duty_u;
    state->pwm_duty[1] = duty_v;
    state->pwm_duty[2] = duty_w;
    state->pwm_updates++;
    return 0;
}

static int board_read_adc(void *ctx, uint16_t *current_ma, uint16_t *bus_mv,
                          uint16_t *temp_c)
{
    nd_bldc_board_state_t *state = ctx;
    if (state == NULL) {
        return -1;
    }
    state->adc_reads++;
    if (current_ma != NULL) {
        *current_ma = state->current_ma;
    }
    if (bus_mv != NULL) {
        *bus_mv = state->bus_mv;
    }
    if (temp_c != NULL) {
        *temp_c = state->temp_c;
    }
    return 0;
}

void nd_bldc_board_init(nd_bldc_board_state_t *state)
{
    if (state == NULL) {
        return;
    }
    memset(state, 0, sizeof(*state));
    state->bus.ctx = state;
    state->bus.write_pwm = board_write_pwm;
    state->bus.read_adc = board_read_adc;
    state->bus_mv = 24000u;
    state->temp_c = 35u;
    (void)BOARD_PWM_UPDATE_DMA;
    (void)BOARD_ADC_SAMPLE_DMA;
    (void)BOARD_UART_TX_DMA;
    (void)BOARD_UART_RX_DMA;
    (void)nd_bldc_board_pins;
    nd_cycle_counter_init();
}

void nd_bldc_board_set_inputs(nd_bldc_board_state_t *state,
                              uint16_t current_ma, uint16_t bus_mv,
                              uint16_t temp_c)
{
    if (state == NULL) {
        return;
    }
    state->current_ma = current_ma;
    state->bus_mv = bus_mv;
    state->temp_c = temp_c;
}

const nd_pwm_adc_sync_bus_t *nd_bldc_board_bus(
    const nd_bldc_board_state_t *state)
{
    return state == NULL ? NULL : &state->bus;
}

uint16_t nd_bldc_board_pwm(const nd_bldc_board_state_t *state, uint8_t phase)
{
    if (state == NULL || phase >= 3u) {
        return 0u;
    }
    return state->pwm_duty[phase];
}
