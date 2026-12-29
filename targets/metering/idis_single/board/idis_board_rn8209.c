#include "targets/metering/idis_single/board/board_rn8209.h"

#include <stddef.h>

#include "board_state.h"
#include "cpu_surport.h"
#include "targets/metering/idis_single/board/rn8209_pins.h"
#include "targets/metering/idis_single/board/uart_driver.h"
#include "lib_ana.h"
#include "lib_uart.h"

/* 6 MHz crystal on this board, the same factor the target calibration uses. */
#define ND_BOARD_RN8209_FR_K 1.676191
#define ND_BOARD_RN8209_UART 3

static const UART_InitType rn8209_uart_config = {
    UART_MODE_Msk,
    UART_PARITY_EVEN_LIB,
    UART_WORDLEN_9B,
    UART_FIRSTBIT_LSB,
    4800 * ND_BOARD_RN8209_FR_K,
};

static void uart_prepare(nd_idis_board_state_t *state)
{
    nd_board_uart_init(state, ND_BOARD_RN8209_UART, &rn8209_uart_config);
    state->uart_ready = 1;
}

static int bus_write(void *ctx, const uint8_t *buf, uint16_t len, int hold_tx)
{
    nd_idis_board_state_t *state = (nd_idis_board_state_t *)ctx;
    size_t index = ND_BOARD_RN8209_UART;
    int result = 0;
    uint16_t i;

    if (state == NULL) {
        return -1;
    }
    if (!state->uart_ready) {
        uart_prepare(state);
    }
    nd_board_uart_tx_enable(state, index, 2);
    for (i = 0; i < len; i++) {
        long timeout = 2000;

        if (nd_board_uart_write(state, index, buf[i]) != 0) {
            result = -1;
            break;
        }
        while (!nd_board_uart_tx_done(state, index)) {
            if (ANA_GetStatus(ANA_STATUS_VDCINDROP)) {
                return ND_RN8209_BUS_POWER_DOWN;
            }
            if (timeout <= 1) {
                result = -1;
                break;
            }
            timeout--;
        }
        if (result != 0) {
            break;
        }
    }
    if (!hold_tx) {
        nd_board_uart_tx_enable(state, index, 0);
    }
    return result;
}

static int bus_read(void *ctx, uint8_t *buf, uint16_t len)
{
    nd_idis_board_state_t *state = (nd_idis_board_state_t *)ctx;
    size_t index = ND_BOARD_RN8209_UART;
    uint16_t i;

    if (state == NULL) {
        return -1;
    }

    nd_board_uart_rx_enable(state, index, 2);
    nd_board_uart_tx_enable(state, index, 0);
    for (i = 0; i < len; i++) {
        long timeout = 5000;

        while (!nd_board_uart_rx_done(state, index)) {
            if (ANA_GetStatus(ANA_STATUS_VDCINDROP)) {
                return ND_RN8209_BUS_POWER_DOWN;
            }
            if (timeout <= 1) {
                return -1;
            }
            timeout--;
        }
        if (nd_board_uart_read(state, index, &buf[i]) != 0) {
            return -1;
        }
    }
    return 0;
}

static void bus_delay(void *ctx, uint32_t us)
{
    (void)ctx;
    mcu_delay_us((uint16_t)us);
}

static void reset_line(void)
{
    nd_rn8209_reset_line_output();
    nd_rn8209_reset_line_set(1);
    mcu_clear_watchdog();
    mcu_delay_us(30000);
    nd_rn8209_reset_line_set(0);
    mcu_clear_watchdog();
    mcu_delay_us(30000);
    nd_rn8209_reset_line_set(1);
    mcu_delay_us(10000);
    nd_rn8209_reset_line_input();
    mcu_clear_watchdog();
    mcu_delay_us(50000);
    mcu_clear_watchdog();
}

static void bus_reset(void *ctx, int power_on)
{
    nd_idis_board_state_t *state = (nd_idis_board_state_t *)ctx;

    if (state == NULL) {
        return;
    }
    reset_line();
    if (power_on) {
        nd_rn8209_tx_line_output();
        nd_rn8209_tx_line_set(1);
        uart_prepare(state);
    }
}

void board_rn8209_init(nd_idis_board_state_t *state)
{
    if (state == NULL) {
        return;
    }
    if (state->rn8209 == NULL) {
        nd_rn8209_config_t config = {
            .bus = {
                .ctx = state,
                .write = bus_write,
                .read = bus_read,
                .delay_us = bus_delay,
                .reset = bus_reset,
            },
        };

        state->rn8209 = nd_rn8209_init(&state->rn8209_storage, &config);
    }
}

nd_rn8209_t *board_rn8209(nd_idis_board_state_t *state)
{
    if (state == NULL) {
        return NULL;
    }
    return state->rn8209;
}
