#include "soc.h"

#include "rn8615_regs.h"

static const uint32_t port_offsets[9] = {
    0x000u, 0x400u, 0x800u, 0xC00u, 0x1000u, 0x1400u, 0x1800u, 0x1C00u,
    0x2C00u
};

static volatile uint32_t *gpio_reg(nd_rn8615_gpio_port_t port, uint32_t off)
{
    return nd_rn8615_reg32(ND_RN8615_GPIO_BASE + port_offsets[port], off);
}

static int valid_pin(nd_rn8615_gpio_port_t port, uint8_t pin)
{
    if (port > ND_RN8615_GPIOL) {
        return 0;
    }
    return pin < (port == ND_RN8615_GPIOL ? 4u : 16u);
}

int nd_rn8615_gpio_config(nd_rn8615_gpio_port_t port, uint8_t pin,
                          nd_rn8615_gpio_mode_t mode, uint8_t alternate)
{
    volatile uint32_t *mode_reg;
    volatile uint32_t *af_reg;
    uint32_t shift;

    if (!valid_pin(port, pin) || (uint32_t)mode > 3u || alternate > 15u) {
        return -1;
    }
    mode_reg = gpio_reg(port, ND_RN8615_GPIO_MODE);
    *mode_reg = (*mode_reg & ~(3u << (pin * 2u)))
                | ((uint32_t)mode << (pin * 2u));
    if (mode == ND_RN8615_GPIO_ALT) {
        af_reg = gpio_reg(port, pin < 8u ? ND_RN8615_GPIO_AFSEL0
                                         : ND_RN8615_GPIO_AFSEL1);
        shift = (uint32_t)(pin < 8u ? pin : pin - 8u) * 4u;
        *af_reg = (*af_reg & ~(0xFu << shift))
                  | ((uint32_t)alternate << shift);
    }
    return 0;
}

int nd_rn8615_gpio_write(nd_rn8615_gpio_port_t port, uint8_t pin, int level)
{
    if (!valid_pin(port, pin)) {
        return -1;
    }
    *gpio_reg(port, level ? ND_RN8615_GPIO_SET : ND_RN8615_GPIO_CLR) =
        1u << pin;
    return 0;
}

int nd_rn8615_gpio_read(nd_rn8615_gpio_port_t port, uint8_t pin)
{
    if (!valid_pin(port, pin)) {
        return -1;
    }
    return (*gpio_reg(port, ND_RN8615_GPIO_IDATA) >> pin) & 1u;
}
