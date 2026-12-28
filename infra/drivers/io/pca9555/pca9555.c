#include "infra/drivers/io/pca9555/pca9555.h"

#include <stddef.h>

enum {
    PCA_IDLE = 0,
    PCA_WRITE_LOW,
    PCA_WRITE_HIGH,
    PCA_READ_LOW,
    PCA_READ_HIGH,
    PCA_DONE,
    PCA_FAILED
};

struct nd_pca9555 {
    nd_pca9555_bus_t bus;
    uint16_t mask;
    uint16_t input_mask;
    uint8_t addr;
    uint8_t op;
    uint8_t state;
    uint8_t low;
};

_Static_assert(sizeof(struct nd_pca9555) <= sizeof(nd_pca9555_storage_t),
               "pca9555 storage too small");
_Static_assert(_Alignof(struct nd_pca9555) <= _Alignof(nd_pca9555_storage_t),
               "pca9555 storage under-aligned");

nd_pca9555_t *nd_pca9555_init(nd_pca9555_storage_t *storage,
                              const nd_pca9555_bus_t *bus)
{
    struct nd_pca9555 *dev;
    if (storage == NULL || bus == NULL || bus->write_reg == NULL
        || bus->read_reg == NULL) {
        return NULL;
    }
    dev = (struct nd_pca9555 *)storage;
    dev->bus = *bus;
    dev->mask = 0u;
    dev->input_mask = 0u;
    dev->addr = 0u;
    dev->op = 0u;
    dev->state = PCA_IDLE;
    dev->low = 0u;
    return dev;
}

nd_pca9555_t *nd_pca9555_start(nd_pca9555_t *dev, uint8_t addr,
                               nd_pca9555_op_t op, uint16_t mask)
{
    if (dev == NULL || addr < 0x20u || addr > 0x27u
        || op > ND_PCA9555_OP_READ_IN) {
        return NULL;
    }
    if (dev->state != PCA_IDLE && dev->state != PCA_DONE
        && dev->state != PCA_FAILED) {
        return NULL;
    }
    dev->addr = addr;
    dev->op = (uint8_t)op;
    dev->mask = mask;
    dev->low = 0u;
    switch (op) {
    case ND_PCA9555_OP_CONFIG:
        dev->state = PCA_WRITE_LOW;
        break;
    case ND_PCA9555_OP_WRITE_OUT:
        dev->state = PCA_WRITE_LOW;
        break;
    case ND_PCA9555_OP_READ_IN:
    default:
        dev->state = PCA_READ_LOW;
        break;
    }
    return dev;
}

int nd_pca9555_step(nd_pca9555_t *dev)
{
    uint8_t value;
    if (dev == NULL) {
        return -1;
    }
    switch (dev->state) {
    case PCA_WRITE_LOW:
        value = (uint8_t)(dev->mask & 0xFFu);
        if (dev->bus.write_reg(dev->bus.ctx, dev->addr,
                               dev->op == ND_PCA9555_OP_CONFIG ? 0x06u : 0x02u,
                               &value, 1u) != 0) {
            dev->state = PCA_FAILED;
            return -1;
        }
        dev->state = PCA_WRITE_HIGH;
        return 0;
    case PCA_WRITE_HIGH:
        value = (uint8_t)((dev->mask >> 8) & 0xFFu);
        if (dev->bus.write_reg(dev->bus.ctx, dev->addr,
                               dev->op == ND_PCA9555_OP_CONFIG ? 0x07u : 0x03u,
                               &value, 1u) != 0) {
            dev->state = PCA_FAILED;
            return -1;
        }
        dev->state = PCA_DONE;
        return 1;
    case PCA_READ_LOW:
        if (dev->bus.read_reg(dev->bus.ctx, dev->addr, 0x00u, &dev->low,
                              1u) != 0) {
            dev->state = PCA_FAILED;
            return -1;
        }
        dev->state = PCA_READ_HIGH;
        return 0;
    case PCA_READ_HIGH:
        if (dev->bus.read_reg(dev->bus.ctx, dev->addr, 0x01u, &value,
                              1u) != 0) {
            dev->state = PCA_FAILED;
            return -1;
        }
        dev->input_mask = (uint16_t)dev->low | ((uint16_t)value << 8);
        dev->state = PCA_DONE;
        return 1;
    case PCA_DONE:
        return 1;
    case PCA_FAILED:
        return -1;
    case PCA_IDLE:
    default:
        return 0;
    }
}

uint16_t nd_pca9555_input(const nd_pca9555_t *dev)
{
    return dev == NULL ? 0u : dev->input_mask;
}
