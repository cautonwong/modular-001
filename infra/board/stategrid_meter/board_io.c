#include "infra/board/stategrid_meter/board_io.h"
#include "target.h"
#include "type_def.h"

static inline uint32_t bitband_addr(uint32_t addr, uint32_t bit)
{
    return (addr & 0xF0000000u) + 0x02000000u
           + ((addr & 0x000FFFFFu) << 5) + (bit << 2);
}

static inline void reg_set(uint32_t addr, uint32_t mask)
{
    *(volatile uint32_t *)addr |= mask;
}

static inline void reg_clear(uint32_t addr, uint32_t mask)
{
    *(volatile uint32_t *)addr &= ~mask;
}

static inline void bit_write(uint32_t addr, uint32_t bit, int high)
{
    *(volatile uint32_t *)bitband_addr(addr, bit) = high ? 1u : 0u;
}

static inline int bit_read(uint32_t addr, uint32_t bit)
{
    return (int)*(volatile uint32_t *)bitband_addr(addr, bit);
}

/* Display. */
void nd_board_backlight_set(int on)
{
    bit_write(GPIOB_DAT, 4, on);
    reg_clear(GPIOB_OEN, BIT(4));
}

/* Communication module event output. */
void nd_board_plc_event_set(int on)
{
    bit_write(GPIOC_DAT, 10, on);
    reg_clear(GPIOC_OEN, BIT(10));
}

/* Relay LED and feedback. */
void nd_board_relay_led_set(int on)
{
    bit_write(GPIOE_DAT, 12, on);
    reg_clear(GPIOE_OEN, BIT(12));
}

void nd_board_relay_feedback_input_enable(void)
{
    reg_set(GPIOC_IE, BIT(8));
    reg_set(GPIOC_OEN, BIT(8));
}

int nd_board_relay_is_off(void)
{
    return bit_read(GPIOC_STS, 8) == 1;
}

/* Meter cover. */
void nd_board_cover_input_enable(void)
{
    reg_set(GPIOA_IE, BIT(14));
    reg_set(GPIOA_OEN, BIT(14));
}

int nd_board_cover_closed(void)
{
    return bit_read(GPIOA_STS, 14) == 1;
}

/* Display key. */
void nd_board_key_input_enable(void)
{
    reg_set(GPIOA_IE, BIT(2));
    reg_set(GPIOA_OEN, BIT(2));
}

int nd_board_key_released(void)
{
    return bit_read(GPIOA_STS, 2) == 1;
}

int nd_board_key_pressed(void)
{
    return bit_read(GPIOA_STS, 2) == 0;
}

/* RS485 direction. */
void nd_board_rs485_receiver_enable(void)
{
    bit_write(GPIOA_DAT, 7, 1);
    reg_clear(GPIOA_OEN, BIT(7));
}

void nd_board_rs485_receiver_disable(void)
{
    bit_write(GPIOA_DAT, 7, 0);
    reg_clear(GPIOA_OEN, BIT(7));
}

void nd_board_rs485_rx_input(void)
{
    reg_set(GPIOA_IE, BIT(12));
    reg_set(GPIOA_OEN, BIT(12));
}

void nd_board_rs485_tx_output(void)
{
    reg_clear(GPIOB_OEN, BIT(2));
    reg_clear(GPIOB_IE, BIT(2));
}

void nd_board_rs485_tx_set(int high)
{
    if (high)
    {
        bit_write(GPIOB_DAT, 2, 1);
    }
}

/* EEPROM and its IIC bus. */
void nd_board_eeprom_power_set(int on)
{
    if (on)
    {
        reg_clear(GPIOC_OEN, BIT(6));
        reg_clear(GPIOC_IE, BIT(6));
        bit_write(GPIOC_DAT, 6, 1);
    }
    else
    {
        bit_write(GPIOC_DAT, 6, 0);
    }
}

void nd_board_iic_sda_output(void)
{
    reg_clear(GPIOC_OEN, BIT(5));
    reg_clear(GPIOC_IE, BIT(5));
}

void nd_board_iic_sda_input(void)
{
    reg_set(GPIOC_IE, BIT(5));
    reg_set(GPIOC_OEN, BIT(5));
}

void nd_board_iic_sda_set(int high)
{
    bit_write(GPIOC_DAT, 5, high);
}

int nd_board_iic_sda_read(void)
{
    return bit_read(GPIOC_STS, 5);
}

void nd_board_iic_scl_output(void)
{
    reg_clear(GPIOC_OEN, BIT(4));
    reg_clear(GPIOC_IE, BIT(4));
}

void nd_board_iic_scl_set(int high)
{
    bit_write(GPIOC_DAT, 4, high);
}

/* SPI NOR flash. */
void nd_board_flash_power_set(int on)
{
    bit_write(GPIOB_DAT, 8, on ? 0 : 1);
    reg_clear(GPIOB_OEN, BIT(8));
}

void nd_board_spi_cs_attention(void)
{
    reg_set(GPIOB_ATT, BIT(9));
}

void nd_board_spi_clk_attention(void)
{
    reg_set(GPIOB_ATT, BIT(10));
}

void nd_board_spi_mosi_attention(void)
{
    reg_set(GPIOB_ATT, BIT(12));
}

void nd_board_spi_miso_input(void)
{
    reg_set(GPIOB_IE, BIT(11));
}

void nd_board_spi_mosi_output(void)
{
    reg_clear(GPIOB_OEN, BIT(12));
}

void nd_board_spi_sck_output(void)
{
    reg_clear(GPIOB_OEN, BIT(10));
}

void nd_board_spi_cs_set(int high)
{
    reg_clear(GPIOB_OEN, BIT(9));
    bit_write(GPIOB_DAT, 9, high);
}

void nd_board_spi_sck_set(int high)
{
    reg_clear(GPIOB_OEN, BIT(10));
    bit_write(GPIOB_DAT, 10, high);
}

void nd_board_spi_mosi_set(int high)
{
    reg_clear(GPIOB_OEN, BIT(12));
    bit_write(GPIOB_DAT, 12, high);
}

int nd_board_spi_miso_read(void)
{
    return bit_read(GPIOB_STS, 11);
}

/* Magnetic latch relay coils. */
void nd_board_relay_on_pulse(int active)
{
    bit_write(GPIOE_DAT, 11, active);
    reg_clear(GPIOE_OEN, BIT(11));
}

void nd_board_relay_off_pulse(int active)
{
    bit_write(GPIOC_DAT, 11, active);
    reg_clear(GPIOC_OEN, BIT(11));
}

/* RN8209 metering chip lines. */
void nd_board_rn8209_reset_line_output(void)
{
    reg_clear(GPIOA_OEN, BIT(15));
    reg_clear(GPIOA_IE, BIT(15));
}

void nd_board_rn8209_reset_line_input(void)
{
    reg_set(GPIOA_IE, BIT(15));
    reg_set(GPIOA_OEN, BIT(15));
}

void nd_board_rn8209_reset_line_set(int high)
{
    bit_write(GPIOA_DAT, 15, high);
}

void nd_board_rn8209_tx_line_output(void)
{
    reg_clear(GPIOB_OEN, BIT(5));
    reg_clear(GPIOB_IE, BIT(5));
}

void nd_board_rn8209_tx_line_set(int high)
{
    if (high)
    {
        bit_write(GPIOB_DAT, 5, 1);
    }
}

/* ESAM chip select and power. */
void nd_board_esam_cs_set(int high)
{
    reg_clear(GPIOC_OEN, BIT(0));
    reg_set(GPIOC_IE, BIT(0));
    bit_write(GPIOC_DAT, 0, high);
}

void nd_board_esam_power_set(int on)
{
    reg_clear(GPIOC_OEN, BIT(7));
    reg_set(GPIOC_IE, BIT(7));
    bit_write(GPIOC_DAT, 7, on ? 0 : 1);
}
