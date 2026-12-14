#include "soc.h"

#include "rn8615_regs.h"

static uint32_t uart_base(uint32_t uart)
{
    if (uart < 6u) {
        return ND_RN8615_UART_BASE + uart * 0x4000u;
    }
    if (uart < 8u) {
        return ND_RN8615_UART_BASE + 0x18000u + (uart - 6u) * 0x4000u;
    }
    return 0u;
}

int nd_rn8615_uart_init(uint32_t uart, uint32_t baud)
{
    uint32_t base = uart_base(uart);
    uint32_t pclk;
    uint64_t divisor;
    uint64_t mantissa;
    uint64_t fraction;

    if (base == 0u || baud == 0u) {
        return -1;
    }
    {
        volatile uint32_t *psw = nd_rn8615_reg32(ND_RN8615_SYSTEM_BASE,
                                                 ND_RN8615_SYS_PSW1);
        volatile uint32_t *mod0 = nd_rn8615_reg32(ND_RN8615_SYSTEM_BASE,
                                                  ND_RN8615_SYS_MOD0_CKE);

        *psw = ND_RN8615_SYS_PSW_UNLOCK;
        *mod0 |= ND_RN8615_MOD0_UART(uart);
        *psw = 0u;
    }
    pclk = nd_rn8615_sys_clock_hz();
    divisor = (uint64_t)baud << 4;
    if (pclk == 0u || (uint64_t)pclk < divisor) {
        return -1;
    }
    mantissa = (uint64_t)pclk / divisor - 1u;
    fraction = ((((uint64_t)(pclk % divisor)) << 14)
                + (divisor >> 1)) / divisor;
    if (mantissa > 0x3FFFu || fraction > 0x3FFFu) {
        return -1;
    }
    *nd_rn8615_reg32(base, ND_RN8615_UART_BAUD) = (uint32_t)mantissa;
    *nd_rn8615_reg32(base, ND_RN8615_UART_FDIV) = (uint32_t)fraction;
    *nd_rn8615_reg32(base, ND_RN8615_UART_CTRL) =
        ND_RN8615_UART_CTRL_DLEN8 | ND_RN8615_UART_CTRL_EN;
    return 0;
}

int nd_rn8615_uart_write(uint32_t uart, const uint8_t *data, uint32_t length)
{
    uint32_t base = uart_base(uart);
    uint32_t index;

    if (base == 0u || data == 0 || length == 0u) {
        return -1;
    }
    for (index = 0u; index < length; index++) {
        uint32_t spins = 0u;

        while ((*nd_rn8615_reg32(base, ND_RN8615_UART_STA)
                & ND_RN8615_UART_STA_TB) != 0u) {
            if (++spins > 1000000u) {
                return -1;
            }
        }
        *nd_rn8615_reg32(base, ND_RN8615_UART_TXDATA) = data[index];
    }
    return 0;
}

int nd_rn8615_uart_try_read(uint32_t uart, uint8_t *byte)
{
    uint32_t base = uart_base(uart);

    if (base == 0u || byte == 0) {
        return -1;
    }
    if ((*nd_rn8615_reg32(base, ND_RN8615_UART_STA)
         & ND_RN8615_UART_STA_RX) == 0u) {
        return 0;
    }
    *byte = (uint8_t)(*nd_rn8615_reg32(base, ND_RN8615_UART_RXDATA) & 0xFFu);
    return 1;
}

int nd_rn8615_uart_irq_enable(uint32_t uart, int on)
{
    uint32_t base = uart_base(uart);
    volatile uint32_t *ctrl;

    if (base == 0u || uart > 2u) {
        return -1;
    }
    ctrl = nd_rn8615_reg32(base, ND_RN8615_UART_CTRL);
    if (on) {
        *ctrl |= ND_RN8615_UART_CTRL_RXIE;
        return nd_rn8615_irq_enable(ND_RN8615_IRQ_UART0 + uart, 0,
                                    ND_RN8615_CLIC_LEVEL_HIGH);
    }
    *ctrl &= ~ND_RN8615_UART_CTRL_RXIE;
    nd_rn8615_irq_disable(ND_RN8615_IRQ_UART0 + uart);
    return 0;
}
