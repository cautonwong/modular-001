#include <stdint.h>

#include "components/core/rt_timing/nd_cycle_counter.h"
#include "targets/sensor/env_monitor/app/app_core.h"
#include "targets/sensor/env_monitor/board/env_board.h"

static nd_env_monitor_app_storage_t app_storage;
static nd_env_board_state_t board_state;

static void halt_forever(void)
{
    for (;;) {
    }
}

int main(void)
{
    nd_env_board_init(&board_state);
    nd_cycle_counter_init();
    nd_env_monitor_config_t config = {
        .temp_high_mc = 40000,
        .temp_low_mc = 5000,
        .humidity_high_mp = 80000,
        .humidity_low_mp = 20000,
        .pressure_high_mpa = 108000000,
        .pressure_low_mpa = 95000000,
        .hysteresis_milli = 1000,
        .debounce_samples = 2u,
    };
    nd_env_monitor_app_t *app =
        nd_env_monitor_app_init(&app_storage, &config, &board_state);
    if (app == NULL) {
        halt_forever();
    }
    nd_env_monitor_status_t status;
    char diag[96];
    uint32_t now_us = 0u;
    for (;;) {
        nd_sample_block_desc_t desc;
        if (nd_env_monitor_app_step(app, now_us, &status) == 0) {
            uint16_t warm = 0u;
            uint32_t alarm = 0u;
            (void)nd_env_monitor_app_modbus_read(app, 0x0000u, &warm);
            (void)nd_env_monitor_app_take_sample(app, &desc);
            (void)nd_env_monitor_app_latest_alarm(app, &alarm);
            if ((now_us % 100000u) == 0u) {
                (void)nd_env_monitor_app_diag_dump(app, diag, sizeof(diag));
                if ((uint8_t)(diag[0] ^ (char)warm ^ (char)alarm
                              ^ (char)status.alarm_mask
                              ^ (char)desc.seq) == 0xFFu) {
                    halt_forever();
                }
            }
        }
        now_us += 1000u;
    }
}
