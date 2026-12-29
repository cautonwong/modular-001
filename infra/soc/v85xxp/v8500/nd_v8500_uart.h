#ifndef ND_V8500_UART_H
#define ND_V8500_UART_H

#include <stddef.h>
#include <stdint.h>

#include "cpu_surport.h"

/* Shared V8500 UART controller primitives (polling path). */
static inline void nd_v8500_uart_init(const void *config, uint8_t index,
                                      uint8_t infrared_enable)
{
    (void)mcu_uart_init((void *)config, index, infrared_enable);
}

static inline void nd_v8500_uart_tx_enable(uint8_t enable, size_t index)
{
    mcu_uart_send_enable(enable != 0 ? 1 : 0, index);
}

static inline void nd_v8500_uart_rx_enable(uint8_t enable, size_t index)
{
    mcu_uart_recive_enable(enable != 0 ? 1 : 0, index);
}

static inline int nd_v8500_uart_write(size_t index, uint8_t byte)
{
    return mcu_uart_send_byte(byte, index) ? 0 : -1;
}

static inline int nd_v8500_uart_tx_done(size_t index)
{
    return mcu_uart_get_tx_status(index);
}

static inline int nd_v8500_uart_read(uint8_t *byte, size_t index)
{
    return mcu_uart_recive_byte(byte, index) ? 0 : -1;
}

static inline int nd_v8500_uart_rx_done(size_t index)
{
    return mcu_uart_get_rx_status(index);
}

#endif
