#include <stdint.h>

#include "targets/metering/stategrid_single/board/board_pins.h"
#include "targets/metering/stategrid_single/board/pin_ops.h"
#include "target.h"

void nd_esam_cs_set(int high)
{
    nd_pin_reg_clear(GPIOC_OEN, BIT(0));
    nd_pin_reg_set(GPIOC_IE, BIT(0));
    nd_pin_write(GPIOC_DAT, 0, high);
}

void nd_esam_power_set(int on)
{
    nd_pin_reg_clear(GPIOC_OEN, BIT(7));
    nd_pin_reg_set(GPIOC_IE, BIT(7));
    nd_pin_write(GPIOC_DAT, 7, on ? 0 : 1);
}

void nd_iic_eeprom_power_set(int on)
{
    if (on)
    {
        nd_pin_reg_clear(GPIOC_OEN, BIT(6));
        nd_pin_reg_clear(GPIOC_IE, BIT(6));
        nd_pin_write(GPIOC_DAT, 6, 1);
    }
    else
    {
        nd_pin_write(GPIOC_DAT, 6, 0);
    }
}

void nd_iic_sda_output(void)
{
    nd_pin_reg_clear(GPIOC_OEN, BIT(5));
    nd_pin_reg_clear(GPIOC_IE, BIT(5));
}

void nd_iic_sda_input(void)
{
    nd_pin_reg_set(GPIOC_IE, BIT(5));
    nd_pin_reg_set(GPIOC_OEN, BIT(5));
}

void nd_iic_sda_set(int high)
{
    nd_pin_write(GPIOC_DAT, 5, high);
}

int nd_iic_sda_read(void)
{
    return nd_pin_read(GPIOC_STS, 5);
}

void nd_iic_scl_output(void)
{
    nd_pin_reg_clear(GPIOC_OEN, BIT(4));
    nd_pin_reg_clear(GPIOC_IE, BIT(4));
}

void nd_iic_scl_set(int high)
{
    nd_pin_write(GPIOC_DAT, 4, high);
}

void nd_relay_on_pulse(int active)
{
    nd_pin_write(GPIOE_DAT, 11, active);
    nd_pin_reg_clear(GPIOE_OEN, BIT(11));
}

void nd_relay_off_pulse(int active)
{
    nd_pin_write(GPIOC_DAT, 11, active);
    nd_pin_reg_clear(GPIOC_OEN, BIT(11));
}

void nd_rn8209_reset_line_output(void)
{
    nd_pin_reg_clear(GPIOA_OEN, BIT(15));
    nd_pin_reg_clear(GPIOA_IE, BIT(15));
}

void nd_rn8209_reset_line_input(void)
{
    nd_pin_reg_set(GPIOA_IE, BIT(15));
    nd_pin_reg_set(GPIOA_OEN, BIT(15));
}

void nd_rn8209_reset_line_set(int high)
{
    nd_pin_write(GPIOA_DAT, 15, high);
}

void nd_rn8209_tx_line_output(void)
{
    nd_pin_reg_clear(GPIOB_OEN, BIT(5));
    nd_pin_reg_clear(GPIOB_IE, BIT(5));
}

void nd_rn8209_tx_line_set(int high)
{
    if (high)
    {
        nd_pin_write(GPIOB_DAT, 5, 1);
    }
}

void nd_spi_flash_power_set(int on)
{
    nd_pin_write(GPIOB_DAT, 8, on ? 0 : 1);
    nd_pin_reg_clear(GPIOB_OEN, BIT(8));
}

void nd_spi_cs_attention(void)
{
    nd_pin_reg_set(GPIOB_ATT, BIT(9));
}

void nd_spi_clk_attention(void)
{
    nd_pin_reg_set(GPIOB_ATT, BIT(10));
}

void nd_spi_mosi_attention(void)
{
    nd_pin_reg_set(GPIOB_ATT, BIT(12));
}

void nd_spi_miso_input(void)
{
    nd_pin_reg_set(GPIOB_IE, BIT(11));
}

void nd_spi_mosi_output(void)
{
    nd_pin_reg_clear(GPIOB_OEN, BIT(12));
}

void nd_spi_sck_output(void)
{
    nd_pin_reg_clear(GPIOB_OEN, BIT(10));
}

void nd_spi_cs_set(int high)
{
    nd_pin_reg_clear(GPIOB_OEN, BIT(9));
    nd_pin_write(GPIOB_DAT, 9, high);
}

void nd_spi_sck_set(int high)
{
    nd_pin_reg_clear(GPIOB_OEN, BIT(10));
    nd_pin_write(GPIOB_DAT, 10, high);
}

void nd_spi_mosi_set(int high)
{
    nd_pin_reg_clear(GPIOB_OEN, BIT(12));
    nd_pin_write(GPIOB_DAT, 12, high);
}

int nd_spi_miso_read(void)
{
    return nd_pin_read(GPIOB_STS, 11);
}

void nd_uart_rs485_receiver_enable(void)
{
    nd_pin_write(GPIOA_DAT, 7, 1);
    nd_pin_reg_clear(GPIOA_OEN, BIT(7));
}

void nd_uart_rs485_receiver_disable(void)
{
    nd_pin_write(GPIOA_DAT, 7, 0);
    nd_pin_reg_clear(GPIOA_OEN, BIT(7));
}

void nd_uart_rs485_rx_input(void)
{
    nd_pin_reg_set(GPIOA_IE, BIT(12));
    nd_pin_reg_set(GPIOA_OEN, BIT(12));
}

void nd_uart_rs485_tx_output(void)
{
    nd_pin_reg_clear(GPIOB_OEN, BIT(2));
    nd_pin_reg_clear(GPIOB_IE, BIT(2));
}

void nd_uart_rs485_tx_set(int high)
{
    if (high)
    {
        nd_pin_write(GPIOB_DAT, 2, 1);
    }
}
