#include "targets/metering/stategrid_single/app/relay_control_ui.h"

#include "domains/power_control/load_control/load_control.h"

void relay_control_ui_key_tick(relay_control_ui_state_t *ui, uint8_t *command,
                               uint8_t key_pressed, uint8_t voltage_ok)
{
    uint8_t value;

    if (!voltage_ok) {
        return;
    }
    value = *command;
    {
        uint8_t clear = 0;
        if ((value & ND_LOAD_REMOTE_ON)
            && (value & (ND_LOAD_REMOTE_OFF | ND_LOAD_REMOTE_ON_ALLOW))) {
            clear = (uint8_t)(ND_LOAD_REMOTE_OFF | ND_LOAD_REMOTE_ON_ALLOW);
        } else if ((value & ND_LOAD_REMOTE_ON_ALLOW)
                   && !(value & (ND_LOAD_REMOTE_ON | ND_LOAD_REMOTE_OFF
                                 | ND_LOAD_REMOTE_PRETRIP_DIRECT
                                 | ND_LOAD_REMOTE_PRETRIP_ALLOW))) {
            clear = ND_LOAD_REMOTE_ON_ALLOW;
        } else {
            return;
        }
        if (key_pressed) {
            if (ui->key_ticks < 2) {
                ui->key_ticks++;
            } else {
                value &= (uint8_t)~clear;
                if (clear != ND_LOAD_REMOTE_ON_ALLOW) {
                    value |= ND_LOAD_REMOTE_ON;
                }
                ui->key_ticks = 0;
                ui->led_flash = 2;
            }
        } else {
            ui->key_ticks = 0;
        }
    }
    *command = value;
}

relay_control_led_t relay_control_ui_led(relay_control_ui_state_t *ui,
                                         uint8_t command, uint8_t relay_true,
                                         uint8_t second_parity)
{
    relay_control_led_t led;

    if (ui->led_flash > 0) {
        ui->led_flash--;
        led.led_blink = 1;
    } else {
        led.led_blink = (uint8_t)(((command & ND_LOAD_REMOTE_ON_ALLOW) && relay_true)
                                  || ((command & ND_LOAD_REMOTE_ON)
                                      && (command & ND_LOAD_REMOTE_OFF)));
    }
    led.led_on = led.led_blink ? (uint8_t)(second_parity & 1) : relay_true;
    return led;
}
