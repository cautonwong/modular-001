#include "infra/drivers/display/ssd1306/ssd1306.h"

#include <stddef.h>

enum {
    SSD_IDLE = 0,
    SSD_CMD_PAGE,
    SSD_CMD_COL_LOW,
    SSD_CMD_COL_HIGH,
    SSD_DATA,
    SSD_DONE,
    SSD_FAILED
};

struct nd_ssd1306 {
    nd_ssd1306_bus_t bus;
    uint8_t data[128];
    uint8_t page;
    uint8_t col;
    uint8_t len;
    uint8_t offset;
    uint8_t state;
};

_Static_assert(sizeof(struct nd_ssd1306) <= sizeof(nd_ssd1306_storage_t),
               "ssd1306 storage too small");
_Static_assert(_Alignof(struct nd_ssd1306) <= _Alignof(nd_ssd1306_storage_t),
               "ssd1306 storage under-aligned");

nd_ssd1306_t *nd_ssd1306_init(nd_ssd1306_storage_t *storage,
                              const nd_ssd1306_bus_t *bus)
{
    struct nd_ssd1306 *dev;
    if (storage == NULL || bus == NULL || bus->write_cmd == NULL
        || bus->write_data == NULL) {
        return NULL;
    }
    dev = (struct nd_ssd1306 *)storage;
    dev->bus = *bus;
    dev->page = 0u;
    dev->col = 0u;
    dev->len = 0u;
    dev->offset = 0u;
    dev->state = SSD_IDLE;
    for (uint32_t index = 0u; index < 128u; index++) {
        dev->data[index] = 0u;
    }
    return dev;
}

nd_ssd1306_t *nd_ssd1306_start(nd_ssd1306_t *dev, uint8_t page, uint8_t col,
                               const uint8_t *data, uint8_t len)
{
    if (dev == NULL || data == NULL || page >= 8u || col >= 128u
        || len == 0u || (uint16_t)col + (uint16_t)len > 128u) {
        return NULL;
    }
    if (dev->state != SSD_IDLE && dev->state != SSD_DONE
        && dev->state != SSD_FAILED) {
        return NULL;
    }
    dev->page = page;
    dev->col = col;
    dev->len = len;
    dev->offset = 0u;
    for (uint32_t index = 0u; index < len; index++) {
        dev->data[index] = data[index];
    }
    dev->state = SSD_CMD_PAGE;
    return dev;
}

int nd_ssd1306_step(nd_ssd1306_t *dev)
{
    uint8_t chunk;
    if (dev == NULL) {
        return -1;
    }
    switch (dev->state) {
    case SSD_CMD_PAGE:
        if (dev->bus.write_cmd(dev->bus.ctx,
                               (uint8_t)(0xB0u | dev->page)) != 0) {
            dev->state = SSD_FAILED;
            return -1;
        }
        dev->state = SSD_CMD_COL_LOW;
        return 0;
    case SSD_CMD_COL_LOW:
        if (dev->bus.write_cmd(dev->bus.ctx,
                               (uint8_t)(dev->col & 0x0Fu)) != 0) {
            dev->state = SSD_FAILED;
            return -1;
        }
        dev->state = SSD_CMD_COL_HIGH;
        return 0;
    case SSD_CMD_COL_HIGH:
        if (dev->bus.write_cmd(dev->bus.ctx,
                               (uint8_t)(0x10u | (dev->col >> 4))) != 0) {
            dev->state = SSD_FAILED;
            return -1;
        }
        dev->state = SSD_DATA;
        return 0;
    case SSD_DATA:
        chunk = (uint8_t)(dev->len - dev->offset);
        if (chunk > ND_SSD1306_CHUNK_MAX) {
            chunk = ND_SSD1306_CHUNK_MAX;
        }
        if (dev->bus.write_data(dev->bus.ctx, &dev->data[dev->offset],
                                chunk) != 0) {
            dev->state = SSD_FAILED;
            return -1;
        }
        dev->offset = (uint8_t)(dev->offset + chunk);
        if (dev->offset >= dev->len) {
            dev->state = SSD_DONE;
            return 1;
        }
        return 0;
    case SSD_DONE:
        return 1;
    case SSD_FAILED:
        return -1;
    case SSD_IDLE:
    default:
        return 0;
    }
}
