#include <stdint.h>

#include "targets/drive/bldc_pump/app/app_core.h"
#include "targets/drive/bldc_pump/board/bldc_board.h"

static nd_bldc_pump_storage_t pump_storage;
static nd_bldc_board_state_t board_state;

static void halt_forever(void)
{
    for (;;) {
    }
}

int main(void)
{
    nd_bldc_board_init(&board_state);
    nd_bldc_board_set_inputs(&board_state, 120u, 24000u, 35u);
    nd_pwm_adc_sync_config_t pwm_config = {
        .bus = *nd_bldc_board_bus(&board_state),
    };
    nd_bldc_foc_config_t foc_config = {
        .limit_ma = 1000,
        .limit_c = 80,
        .stall_limit = 3u,
    };
    nd_bldc_pump_t *pump = nd_bldc_pump_init(&pump_storage, &foc_config,
                                             &pwm_config);
    if (pump == NULL) {
        halt_forever();
    }
    if (nd_bldc_pump_modbus_write(pump, 0x0000u, 600u, NULL) != 0
        || nd_bldc_pump_modbus_write(pump, 0x0009u, 1u, NULL) != 0) {
        halt_forever();
    }
    nd_bldc_foc_input_t input = {
        .i_peak_ma = 120,
        .v_bus_mv = 24000,
        .temp_c = 35,
        .angle_q15 = 0u,
        .speed_rpm = 1234u,
        .stall_ticks = 0u,
    };
    char diag[96];
    uint32_t now_us = 0u;
    for (;;) {
        nd_bldc_foc_output_t output;
        nd_sample_block_desc_t desc;
        nd_rt_cycle_stats_t cycle;
        nd_rt_crit_stats_t crit;
        uint16_t fault = 0u;
        uint32_t latest = 0u;
        input.angle_q15 = (uint16_t)(now_us & 0x7FFFu);
        if (nd_bldc_pump_step(pump, &input, now_us, &output) == 0) {
            (void)nd_bldc_pump_modbus_read(pump, 0x0008u, &fault);
            (void)nd_bldc_pump_take_sample(pump, &desc);
            (void)nd_bldc_pump_take_latest(pump, &latest);
            (void)nd_bldc_pump_timing_stats(pump, &cycle, &crit);
            if ((now_us % 10000u) == 0u) {
                (void)nd_bldc_pump_diag_dump(pump, diag, sizeof(diag));
                if ((uint8_t)(diag[0] ^ (char)fault ^ (char)latest
                              ^ (char)cycle.invocations
                              ^ (char)crit.invocations) == 0xFFu) {
                    halt_forever();
                }
            }
        }
        now_us += 40u;
    }
}
