#ifndef ND_BOARD_IO_H
#define ND_BOARD_IO_H

/* Semantic board controls used by the application and target layers. */
#define ND_ADC_CHANNEL_BATTERY 2
#define ND_ADC_CHANNEL_TEMPERATURE 10

#define ND_UART_RS4851 0
#define ND_UART_MODULE 4
#define ND_UART_IR 5

void nd_board_backlight_set(int on);
void nd_board_plc_event_set(int on);
void nd_board_relay_led_set(int on);
void nd_board_relay_feedback_input_enable(void);
int nd_board_relay_is_off(void);
void nd_board_cover_input_enable(void);
int nd_board_cover_closed(void);
void nd_board_key_input_enable(void);
int nd_board_key_released(void);
int nd_board_key_pressed(void);
void nd_board_rs485_receiver_enable(void);
void nd_board_rs485_receiver_disable(void);
void nd_board_rs485_rx_input(void);
void nd_board_rs485_tx_output(void);
void nd_board_rs485_tx_set(int high);

/* EEPROM and its IIC bus. */
void nd_board_eeprom_power_set(int on);
void nd_board_iic_sda_output(void);
void nd_board_iic_sda_input(void);
void nd_board_iic_sda_set(int high);
int nd_board_iic_sda_read(void);
void nd_board_iic_scl_output(void);
void nd_board_iic_scl_set(int high);

/* SPI NOR flash. */
void nd_board_flash_power_set(int on);
void nd_board_spi_cs_attention(void);
void nd_board_spi_clk_attention(void);
void nd_board_spi_mosi_attention(void);
void nd_board_spi_miso_input(void);
void nd_board_spi_mosi_output(void);
void nd_board_spi_sck_output(void);
void nd_board_spi_cs_set(int high);
void nd_board_spi_sck_set(int high);
void nd_board_spi_mosi_set(int high);
int nd_board_spi_miso_read(void);

/* Magnetic latch relay coils. */
void nd_board_relay_on_pulse(int active);
void nd_board_relay_off_pulse(int active);

/* RN8209 metering chip lines. */
void nd_board_rn8209_reset_line_output(void);
void nd_board_rn8209_reset_line_input(void);
void nd_board_rn8209_reset_line_set(int high);
void nd_board_rn8209_tx_line_output(void);
void nd_board_rn8209_tx_line_set(int high);

/* ESAM chip select and power. */
void nd_board_esam_cs_set(int high);
void nd_board_esam_power_set(int on);

#endif
