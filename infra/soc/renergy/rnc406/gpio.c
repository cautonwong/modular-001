#include "soc.h"

#define REG32(address) (*(volatile uint32_t *)(uintptr_t)(address))
#define GPIO(port, offset) ((port) + (offset))

int nd_rnc406_gpio_mode(uintptr_t port_base, unsigned pin, unsigned mode,
                        unsigned pull)
{
    uint32_t shift;
    uint32_t value;
    uint32_t mask;

    if (pin > 15u || mode > ND_RNC406_GPIO_MODE_ANALOG || pull > 2u) {
        return -1;
    }
    shift = pin * 2u;
    mask = 3u << shift;

    value = REG32(GPIO(port_base, ND_RNC406_GPIO_MODE));
    REG32(GPIO(port_base, ND_RNC406_GPIO_MODE)) =
        (value & ~mask) | ((mode & 3u) << shift);
    value = REG32(GPIO(port_base, ND_RNC406_GPIO_UPDN));
    REG32(GPIO(port_base, ND_RNC406_GPIO_UPDN)) =
        (value & ~mask) | ((pull & 3u) << shift);
    if (mode == ND_RNC406_GPIO_MODE_ANALOG) {
        REG32(GPIO(port_base, ND_RNC406_GPIO_AEN)) |= (1u << pin);
    } else {
        REG32(GPIO(port_base, ND_RNC406_GPIO_AEN)) &= ~(1u << pin);
    }
    return 0;
}

void nd_rnc406_gpio_af(uintptr_t port_base, unsigned pin, unsigned af)
{
    uint32_t offset;
    uint32_t shift;
    uint32_t value;

    if (pin > 15u) {
        return;
    }
    if (pin < 8u) {
        offset = ND_RNC406_GPIO_AFSEL0;
        shift = pin * 4u;
    } else {
        offset = ND_RNC406_GPIO_AFSEL1;
        shift = (pin - 8u) * 4u;
    }
    value = REG32(GPIO(port_base, offset));
    REG32(GPIO(port_base, offset)) =
        (value & ~(0xFu << shift)) | ((af & 0xFu) << shift);
}

void nd_rnc406_gpio_write(uintptr_t port_base, unsigned pin, int high)
{
    if (pin > 15u) {
        return;
    }
    if (high) {
        REG32(GPIO(port_base, ND_RNC406_GPIO_SET)) = 1u << pin;
    } else {
        REG32(GPIO(port_base, ND_RNC406_GPIO_CLR)) = 1u << pin;
    }
}

int nd_rnc406_gpio_read(uintptr_t port_base, unsigned pin)
{
    if (pin > 15u) {
        return -1;
    }
    return (int)((REG32(GPIO(port_base, ND_RNC406_GPIO_IDATA)) >> pin) & 1u);
}
