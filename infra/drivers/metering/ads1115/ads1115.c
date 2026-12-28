#include "infra/drivers/metering/ads1115/ads1115.h"

#include <stddef.h>

enum {
    ADS_IDLE = 0,
    ADS_WRITE_CONFIG,
    ADS_POLL,
    ADS_READ_RESULT,
    ADS_DONE,
    ADS_FAILED
};

struct nd_ads1115 {
    nd_ads1115_bus_t bus;
    uint16_t config;
    int16_t result;
    uint8_t addr;
    uint8_t max_polls;
    uint8_t polls;
    uint8_t state;
};

_Static_assert(sizeof(struct nd_ads1115) <= sizeof(nd_ads1115_storage_t),
               "ads1115 storage too small");
_Static_assert(_Alignof(struct nd_ads1115) <= _Alignof(nd_ads1115_storage_t),
               "ads1115 storage under-aligned");

nd_ads1115_t *nd_ads1115_init(nd_ads1115_storage_t *storage,
                              const nd_ads1115_bus_t *bus)
{
    struct nd_ads1115 *dev;
    if (storage == NULL || bus == NULL || bus->write_reg16 == NULL
        || bus->read_reg16 == NULL) {
        return NULL;
    }
    dev = (struct nd_ads1115 *)storage;
    dev->bus = *bus;
    dev->config = 0u;
    dev->result = 0;
    dev->addr = 0u;
    dev->max_polls = 0u;
    dev->polls = 0u;
    dev->state = ADS_IDLE;
    return dev;
}

nd_ads1115_t *nd_ads1115_start(nd_ads1115_t *dev, uint8_t addr,
                               uint8_t channel, uint8_t pga,
                               uint8_t max_polls)
{
    if (dev == NULL || addr < 0x48u || addr > 0x4Bu || channel >= 4u
        || pga >= 6u || max_polls == 0u || max_polls > 16u) {
        return NULL;
    }
    if (dev->state != ADS_IDLE && dev->state != ADS_DONE
        && dev->state != ADS_FAILED) {
        return NULL;
    }
    dev->addr = addr;
    dev->max_polls = max_polls;
    dev->polls = 0u;
    dev->result = 0;
    dev->config = (uint16_t)(0x8000u | ((uint16_t)(0x4u + channel) << 12)
                             | ((uint16_t)pga << 9) | 0x0180u);
    dev->state = ADS_WRITE_CONFIG;
    return dev;
}

int nd_ads1115_step(nd_ads1115_t *dev, int16_t *out_result)
{
    uint16_t value = 0u;
    if (dev == NULL) {
        return -1;
    }
    switch (dev->state) {
    case ADS_WRITE_CONFIG:
        if (dev->bus.write_reg16(dev->bus.ctx, dev->addr, 0x01u,
                                 dev->config) != 0) {
            dev->state = ADS_FAILED;
            return -1;
        }
        dev->state = ADS_POLL;
        return 0;
    case ADS_POLL:
        if (dev->bus.read_reg16(dev->bus.ctx, dev->addr, 0x01u, &value) != 0) {
            dev->state = ADS_FAILED;
            return -1;
        }
        dev->polls++;
        if ((value & 0x8000u) != 0u) {
            dev->state = ADS_READ_RESULT;
            return 0;
        }
        if (dev->polls >= dev->max_polls) {
            dev->state = ADS_FAILED;
            return -1;
        }
        return 0;
    case ADS_READ_RESULT:
        if (dev->bus.read_reg16(dev->bus.ctx, dev->addr, 0x00u, &value) != 0) {
            dev->state = ADS_FAILED;
            return -1;
        }
        dev->result = (int16_t)value;
        dev->state = ADS_DONE;
        if (out_result != NULL) {
            *out_result = dev->result;
        }
        return 1;
    case ADS_DONE:
        if (out_result != NULL) {
            *out_result = dev->result;
        }
        return 1;
    case ADS_FAILED:
        return -1;
    case ADS_IDLE:
    default:
        return 0;
    }
}

uint8_t nd_ads1115_polls(const nd_ads1115_t *dev)
{
    return dev == NULL ? 0u : dev->polls;
}
