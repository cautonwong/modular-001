#include "targets/metering/stategrid_single/board/board_io.h"
#include "targets/metering/stategrid_single/board/pin_ops.h"
#include "target.h"

uint32_t nd_pin_bitband_addr(uint32_t addr, uint32_t bit)
{
    return (addr & 0xF0000000u) + 0x02000000u
           + ((addr & 0x000FFFFFu) << 5) + (bit << 2);
}

void nd_pin_reg_set(uint32_t addr, uint32_t mask)
{
    *(volatile uint32_t *)addr |= mask;
}

void nd_pin_reg_clear(uint32_t addr, uint32_t mask)
{
    *(volatile uint32_t *)addr &= ~mask;
}

void nd_pin_write(uint32_t addr, uint32_t bit, int high)
{
    *(volatile uint32_t *)nd_pin_bitband_addr(addr, bit) = high ? 1u : 0u;
}

int nd_pin_read(uint32_t addr, uint32_t bit)
{
    return (int)*(volatile uint32_t *)nd_pin_bitband_addr(addr, bit);
}

/* Display. */
void nd_board_backlight_set(int on)
{
    nd_pin_write(GPIOB_DAT, 4, on);
    nd_pin_reg_clear(GPIOB_OEN, BIT(4));
}

/* Communication module event output. */
void nd_board_plc_event_set(int on)
{
    nd_pin_write(GPIOC_DAT, 10, on);
    nd_pin_reg_clear(GPIOC_OEN, BIT(10));
}

/* Relay LED and feedback. */
void nd_board_relay_led_set(int on)
{
    nd_pin_write(GPIOE_DAT, 12, on);
    nd_pin_reg_clear(GPIOE_OEN, BIT(12));
}

void nd_board_relay_feedback_input_enable(void)
{
    nd_pin_reg_set(GPIOC_IE, BIT(8));
    nd_pin_reg_set(GPIOC_OEN, BIT(8));
}

int nd_board_relay_is_off(void)
{
    return nd_pin_read(GPIOC_STS, 8) == 1;
}

/* Meter cover. */
void nd_board_cover_input_enable(void)
{
    nd_pin_reg_set(GPIOA_IE, BIT(14));
    nd_pin_reg_set(GPIOA_OEN, BIT(14));
}

int nd_board_cover_closed(void)
{
    return nd_pin_read(GPIOA_STS, 14) == 1;
}

/* Display key. */
void nd_board_key_input_enable(void)
{
    nd_pin_reg_set(GPIOA_IE, BIT(2));
    nd_pin_reg_set(GPIOA_OEN, BIT(2));
}

int nd_board_key_released(void)
{
    return nd_pin_read(GPIOA_STS, 2) == 1;
}

int nd_board_key_pressed(void)
{
    return nd_pin_read(GPIOA_STS, 2) == 0;
}
