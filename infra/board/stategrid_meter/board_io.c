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

void nd_board_rs485_receiver_disable(void)
{
    RS485_RCV_DIS();
}

void nd_board_rs485_rx_input(void)
{
    RS485_RX_INPUT();
}

void nd_board_rs485_tx_output(void)
{
    RS485_TX_OUTPUT();
}

void nd_board_rs485_tx_set(int high)
{
    if (high)
    {
        RS485_TX_HIGH();
    }
}

void nd_board_eeprom_power_set(int on)
{
    if (on)
    {
        EEVDD_DOUT_1();
    }
    else
    {
        EEVDD_DOUT_0();
    }
}

void nd_board_iic_sda_output(void)
{
    SDA_OUTPUT();
}

void nd_board_iic_sda_input(void)
{
    SDA_INPUT();
}

void nd_board_iic_sda_set(int high)
{
    if (high)
    {
        SDA_DOUT_1();
    }
    else
    {
        SDA_DOUT_0();
    }
}

int nd_board_iic_sda_read(void)
{
    return SDA_GET_DIN();
}

void nd_board_iic_scl_output(void)
{
    SCL_OUTPUT();
}

void nd_board_iic_scl_set(int high)
{
    if (high)
    {
        SCL_DOUT_1();
    }
    else
    {
        SCL_DOUT_0();
    }
}

void nd_board_flash_power_set(int on)
{
    if (on)
    {
        FLS_VDD_OPEN();
    }
    else
    {
        FLS_VDD_CLOSE();
    }
}

void nd_board_spi_cs_attention(void)
{
    SPI_CS_ATT();
}

void nd_board_spi_clk_attention(void)
{
    SPI_CLK_ATT();
}

void nd_board_spi_mosi_attention(void)
{
    SPI_MOSI_ATT();
}

void nd_board_spi_miso_input(void)
{
    SPI_MISO_IN();
}

void nd_board_spi_mosi_output(void)
{
    SPI_MOSI_OUT();
}

void nd_board_spi_sck_output(void)
{
    SPI_SCK_OUT();
}

void nd_board_spi_cs_set(int high)
{
    if (high)
    {
        DO_CS_HIGH();
    }
    else
    {
        DO_CS_LOW();
    }
}

void nd_board_spi_sck_set(int high)
{
    if (high)
    {
        DO_SCK_HIGH();
    }
    else
    {
        DO_SCK_LOW();
    }
}

void nd_board_spi_mosi_set(int high)
{
    if (high)
    {
        DO_MOSI_HIGH();
    }
    else
    {
        DO_MOSI_LOW();
    }
}

int nd_board_spi_miso_read(void)
{
    return DO_MISO_RD();
}

void nd_board_relay_on_pulse(int active)
{
    if (active)
    {
        REALY_ON_ACTIVE();
    }
    else
    {
        REALY_ON_DIS_ACTIVE();
    }
}

void nd_board_relay_off_pulse(int active)
{
    if (active)
    {
        REALY_OFF_ACTIVE();
    }
    else
    {
        REALY_OFF_DIS_ACTIVE();
    }
}

void nd_board_rn8209_reset_line_output(void)
{
    PIN_RN8209_RX_OUT_MODE();
}

void nd_board_rn8209_reset_line_input(void)
{
    PIN_RN8209_RX_IN_MODE();
}

void nd_board_rn8209_reset_line_set(int high)
{
    if (high)
    {
        PIN_RN8209_RX_OUT_HIGH();
    }
    else
    {
        PIN_RN8209_RX_OUT_LOW();
    }
}

void nd_board_rn8209_tx_line_output(void)
{
    PIN_RN8209_TX_OUT_MODE();
}

void nd_board_rn8209_tx_line_set(int high)
{
    if (high)
    {
        PIN_RN8209_TX_OUT_HIGH();
    }
}

void nd_board_esam_cs_set(int high)
{
    if (high)
    {
        ESAM_CS_HIGH();
    }
    else
    {
        ESAM_CS_LOW();
    }
}

void nd_board_esam_power_set(int on)
{
    if (on)
    {
        ESAM_POWER_CTRL_ON();
    }
    else
    {
        ESAM_POWER_CTRL_OFF();
    }
}
