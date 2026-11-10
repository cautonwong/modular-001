#include "infra/board/stategrid_meter/board_io.h"
#include "infra/board/stategrid_meter/pin_function_def.h"

void nd_board_backlight_set(int on)
{
    if (on)
    {
        LCD_BACK_LIGHT_OPEN();
    }
    else
    {
        LCD_BACK_LIGHT_CLOSE();
    }
}

void nd_board_plc_event_set(int on)
{
    if (on)
    {
        PLC_EVENOUT_EN();
    }
    else
    {
        PLC_EVENOUT_DIS();
    }
}

void nd_board_relay_led_set(int on)
{
    if (on)
    {
        RELAY_LED_OPEN();
    }
    else
    {
        RELAY_LED_CLOSE();
    }
}

void nd_board_relay_feedback_input_enable(void)
{
    RELAY_CHECK_IN();
}

int nd_board_relay_is_off(void)
{
    return RELAY_CHECK() == 1;
}

void nd_board_cover_input_enable(void)
{
    METER_COVER_INPUT();
}

int nd_board_cover_closed(void)
{
    return METER_COVER_GET_DIN() == METER_COVER_OPEN_LEVE;
}

void nd_board_key_input_enable(void)
{
    DISPLAY_KEY_INPUT();
}

int nd_board_key_released(void)
{
    return DISPLAY_KEY_GET_DIN() == 1;
}

int nd_board_key_pressed(void)
{
    return DISPLAY_KEY_GET_DIN() == 0;
}

void nd_board_rs485_receiver_enable(void)
{
    RS485_RCV_EN();
}
