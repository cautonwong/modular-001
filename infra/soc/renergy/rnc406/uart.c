#include "soc.h"

#define REG32(address) (*(volatile uint32_t *)(uintptr_t)(address))
#define UART(base, offset) ((base) + (offset))
#define UART_WAIT_LOOPS 100000u

int nd_rnc406_uart_init(uintptr_t base, uint32_t clock_div)
{
    REG32(UART(base, ND_RNC406_UART_CTRL)) = 0u;
    REG32(UART(base, ND_RNC406_UART_BAUD)) =
        ND_RNC406_UART_BAUD_CLKDIV(clock_div);
    REG32(UART(base, ND_RNC406_UART_STA)) = 0xFFFFFFFFu;
    REG32(UART(base, ND_RNC406_UART_CTRL)) =
        ND_RNC406_UART_CTRL_EN | ND_RNC406_UART_CTRL_DATLEN(3u);
    return 0;
}

void nd_rnc406_uart_write(uintptr_t base, const uint8_t *data, uint32_t len)
{
    if (data == 0) {
        return;
    }
    for (uint32_t i = 0u; i < len; i++) {
        uint32_t wait = 0u;
        while ((REG32(UART(base, ND_RNC406_UART_STA))
                & ND_RNC406_UART_STA_TXE) == 0u) {
            if (++wait >= UART_WAIT_LOOPS) {
                return;
            }
        }
        REG32(UART(base, ND_RNC406_UART_TXD)) =
            ND_RNC406_UART_TXD_DATA(data[i]);
    }
}

int nd_rnc406_uart_read(uintptr_t base, uint8_t *byte)
{
    if (byte == 0) {
        return -1;
    }
    if ((REG32(UART(base, ND_RNC406_UART_STA)) & ND_RNC406_UART_STA_RX)
        == 0u) {
        return 0;
    }
    *byte = (uint8_t)(REG32(UART(base, ND_RNC406_UART_RXD))
                      & ND_RNC406_UART_RXD_DATA);
    return 1;
}

void nd_rnc406_uart_irq(uintptr_t base, int rx, int tx)
{
    uint32_t control = REG32(UART(base, ND_RNC406_UART_CTRL));
    control &= ~(ND_RNC406_UART_CTRL_RXIE | ND_RNC406_UART_CTRL_TXIE
                 | ND_RNC406_UART_CTRL_ERRIE);
    if (rx) {
        control |= ND_RNC406_UART_CTRL_RXIE | ND_RNC406_UART_CTRL_ERRIE;
    }
    if (tx) {
        control |= ND_RNC406_UART_CTRL_TXIE;
    }
    REG32(UART(base, ND_RNC406_UART_CTRL)) = control;
}

uint32_t nd_rnc406_uart_status(uintptr_t base)
{
    return REG32(UART(base, ND_RNC406_UART_STA));
}

void nd_rnc406_uart_clear(uintptr_t base, uint32_t flags)
{
    REG32(UART(base, ND_RNC406_UART_STA)) =
        flags & ~(ND_RNC406_UART_STA_TXE);
}
