#include "infra/drivers/storage/eeprom/eeprom.h"

#include <stddef.h>
#include <string.h>

struct nd_eeprom {
    nd_eeprom_config_t config;
};

_Static_assert(sizeof(struct nd_eeprom) <= sizeof(nd_eeprom_storage_t),
               "eeprom storage too small");

enum {
    EEPROM_ASYNC_MATCH = 0,
    EEPROM_ASYNC_WRITE,
    EEPROM_ASYNC_WAIT,
    EEPROM_ASYNC_VERIFY,
    EEPROM_ASYNC_DONE,
    EEPROM_ASYNC_FAILED
};

struct nd_eeprom_async {
    uint8_t state;
    uint8_t attempts;
    uint16_t page_size;
    uint16_t page_write_ms;
    uint32_t base_addr;
    uint32_t addr;
    const uint8_t *base_buf;
    const uint8_t *buf;
    uint16_t base_len;
    uint16_t len;
    uint16_t seg_len;
    uint16_t offset;
    uint32_t wait_until_ms;
    uint8_t probe[ND_EEPROM_VERIFY_CHUNK];
};

_Static_assert(sizeof(struct nd_eeprom_async)
                   <= sizeof(nd_eeprom_async_storage_t),
               "eeprom async storage too small");

#if defined(__arm__)
__attribute__((weak, noinline)) int nd_eeprom_bus_read(const nd_eeprom_bus_t *bus, uint8_t device,
                                                       uint16_t addr, uint8_t *buf, uint16_t len)
{
    return bus->read(bus->ctx, device, addr, buf, len);
}
__attribute__((weak, noinline)) int nd_eeprom_bus_write(const nd_eeprom_bus_t *bus, uint8_t device,
                                                        uint16_t addr, const uint8_t *buf, uint16_t len)
{
    return bus->write(bus->ctx, device, addr, buf, len);
}
__attribute__((weak, noinline)) void nd_eeprom_bus_delay_us(const nd_eeprom_bus_t *bus, uint32_t us)
{
    if (bus->delay_us != NULL) {
        bus->delay_us(bus->ctx, us);
    }
}
#endif

static __attribute__((noinline)) int read_once(nd_eeprom_t *dev, uint16_t addr,
                                               uint8_t *buf, uint16_t len)
{
#if defined(__arm__)
    return nd_eeprom_bus_read(&dev->config.bus, dev->config.device_address,
                              addr, buf, len);
#else
    return dev->config.bus.read(dev->config.bus.ctx, dev->config.device_address,
                                addr, buf, len);
#endif
}

nd_eeprom_t *nd_eeprom_init(nd_eeprom_storage_t *storage,
                            const nd_eeprom_config_t *config)
{
    struct nd_eeprom *dev = (struct nd_eeprom *)storage;

#if defined(__arm__)
    if (dev == NULL || config == NULL || config->page_size == 0
        || (config->page_size & (config->page_size - 1u)) != 0) {
        return NULL;
    }
#else
    if (dev == NULL || config == NULL || config->bus.read == NULL
        || config->bus.write == NULL || config->page_size == 0
        || (config->page_size & (config->page_size - 1u)) != 0) {
        return NULL;
    }
#endif
    dev->config = *config;
    /* The bus port carries a 16-bit address, so the useful capacity stops at
     * 64 KiB; clamping here makes the existing range checks reject the
     * unaddressable upper half instead of aliasing it onto address zero. */
    if (dev->config.size > 0x10000u) {
        dev->config.size = 0x10000u;
    }
    if (dev->config.page_write_ms == 0u) {
        dev->config.page_write_ms = ND_EEPROM_DEFAULT_PAGE_WRITE_MS;
    }
    return dev;
}

int nd_eeprom_read(nd_eeprom_t *dev, uint32_t addr, uint8_t *buf, uint16_t len)
{
    uint8_t attempt;

    if (dev == NULL || buf == NULL || addr > dev->config.size
        || len > dev->config.size - addr) {
        return -1;
    }
    for (attempt = 0; attempt < ND_EEPROM_WRITE_ATTEMPTS; attempt++) {
        if (read_once(dev, (uint16_t)addr, buf, len) == 0) {
            return 0;
        }
    }
    return -1;
}

static uint16_t segment_length(const struct nd_eeprom_async *op)
{
    uint16_t in_page = (uint16_t)(op->page_size
                                  - (op->addr & (op->page_size - 1u)));

    return in_page < op->len ? in_page : op->len;
}

static __attribute__((noinline)) void begin_segment(struct nd_eeprom_async *op)
{
    op->seg_len = segment_length(op);
    op->offset = 0u;
}

static void begin_write(nd_eeprom_async_t *op)
{
    op->addr = op->base_addr;
    op->buf = op->base_buf;
    op->len = op->base_len;
    op->attempts = 0u;
    begin_segment(op);
    op->state = EEPROM_ASYNC_WRITE;
}

nd_eeprom_async_t *nd_eeprom_write_start(nd_eeprom_t *dev,
                                         nd_eeprom_async_storage_t *storage,
                                         uint32_t addr, const uint8_t *buf,
                                         uint16_t len, uint32_t now_ms)
{
    struct nd_eeprom_async *op = (struct nd_eeprom_async *)storage;

    (void)now_ms;
    if (dev == NULL || storage == NULL || buf == NULL
        || addr > dev->config.size || len > dev->config.size - addr) {
        return NULL;
    }
    op->state = EEPROM_ASYNC_MATCH;
    op->page_size = dev->config.page_size;
    op->page_write_ms = dev->config.page_write_ms;
    op->base_addr = addr;
    op->addr = addr;
    op->base_buf = buf;
    op->buf = buf;
    op->base_len = len;
    op->len = len;
    op->offset = 0u;
    if (len == 0u) {
        op->state = EEPROM_ASYNC_DONE;
    }
    return op;
}

int nd_eeprom_write_step(nd_eeprom_t *dev, nd_eeprom_async_t *op,
                         uint32_t now_ms)
{
    uint16_t chunk;

    if (dev == NULL || op == NULL) {
        return -1;
    }
    switch (op->state) {
    case EEPROM_ASYNC_MATCH:
        if (op->offset >= op->len) {
            op->state = EEPROM_ASYNC_DONE;
            return 1;
        }
        chunk = (uint16_t)(op->len - op->offset);
        if (chunk > ND_EEPROM_VERIFY_CHUNK) {
            chunk = ND_EEPROM_VERIFY_CHUNK;
        }
        if (read_once(dev, (uint16_t)(op->base_addr + op->offset), op->probe,
                      chunk) != 0
            || memcmp(op->probe, op->base_buf + op->offset, chunk) != 0) {
            begin_write(op);
            return 0;
        }
        op->offset = (uint16_t)(op->offset + chunk);
        return 0;

    case EEPROM_ASYNC_WRITE:
#if defined(__arm__)
        if (nd_eeprom_bus_write(&dev->config.bus, dev->config.device_address,
                                (uint16_t)op->addr, op->buf,
                                op->seg_len) != 0) {
#else
        if (dev->config.bus.write(dev->config.bus.ctx,
                                  dev->config.device_address,
                                  (uint16_t)op->addr, op->buf,
                                  op->seg_len) != 0) {
#endif
            op->attempts++;
            if (op->attempts >= ND_EEPROM_WRITE_ATTEMPTS) {
                op->state = EEPROM_ASYNC_FAILED;
                return -1;
            }
            return 0;
        }
        op->wait_until_ms = now_ms + op->page_write_ms;
        op->state = EEPROM_ASYNC_WAIT;
        return 0;

    case EEPROM_ASYNC_WAIT:
        if ((int32_t)(now_ms - op->wait_until_ms) < 0) {
            return 0;
        }
        op->offset = 0u;
        op->state = EEPROM_ASYNC_VERIFY;
        return 0;

    case EEPROM_ASYNC_VERIFY:
        chunk = (uint16_t)(op->seg_len - op->offset);
        if (chunk > ND_EEPROM_VERIFY_CHUNK) {
            chunk = ND_EEPROM_VERIFY_CHUNK;
        }
        if (read_once(dev, (uint16_t)(op->addr + op->offset), op->probe,
                      chunk) != 0
            || memcmp(op->probe, op->buf + op->offset, chunk) != 0) {
            op->attempts++;
            if (op->attempts >= ND_EEPROM_WRITE_ATTEMPTS) {
                op->state = EEPROM_ASYNC_FAILED;
                return -1;
            }
            op->state = EEPROM_ASYNC_WRITE;
            return 0;
        }
        op->offset = (uint16_t)(op->offset + chunk);
        if (op->offset < op->seg_len) {
            return 0;
        }
        op->addr += op->seg_len;
        op->buf += op->seg_len;
        op->len = (uint16_t)(op->len - op->seg_len);
        op->attempts = 0u;
        if (op->len == 0u) {
            op->state = EEPROM_ASYNC_DONE;
            return 1;
        }
        begin_segment(op);
        op->state = EEPROM_ASYNC_WRITE;
        return 0;

    case EEPROM_ASYNC_DONE:
        return 1;
    case EEPROM_ASYNC_FAILED:
    default:
        return -1;
    }
}

int nd_eeprom_async_waiting(const nd_eeprom_async_t *op)
{
    return op != NULL && op->state == EEPROM_ASYNC_WAIT;
}

void nd_eeprom_async_abort(nd_eeprom_async_t *op)
{
    if (op != NULL) {
        op->state = EEPROM_ASYNC_FAILED;
    }
}

int nd_eeprom_write(nd_eeprom_t *dev, uint32_t addr, const uint8_t *buf,
                    uint16_t len)
{
    nd_eeprom_async_storage_t storage;
    nd_eeprom_async_t *op;
    uint32_t now = 0u;
    uint32_t pages;
    uint32_t chunks;
    uint32_t max_ms;
    int result;

    op = nd_eeprom_write_start(dev, &storage, addr, buf, len, now);
    if (op == NULL) {
        return -1;
    }
    pages = ((uint32_t)op->base_len + op->page_size - 1u) / op->page_size + 1u;
    chunks = ((uint32_t)op->page_size + ND_EEPROM_VERIFY_CHUNK - 1u)
             / ND_EEPROM_VERIFY_CHUNK;
    max_ms = pages * (chunks + ND_EEPROM_WRITE_ATTEMPTS
                                 * ((uint32_t)op->page_write_ms + chunks + 2u));
    for (now = 0u; now <= max_ms; now++) {
        result = nd_eeprom_write_step(dev, op, now);
        if (result != 0) {
            return result > 0 ? 0 : -1;
        }
#if defined(__arm__)
        if (nd_eeprom_async_waiting(op)) {
            nd_eeprom_bus_delay_us(&dev->config.bus, 1000u);
        }
#else
        if (nd_eeprom_async_waiting(op) && dev->config.bus.delay_us != NULL) {
            dev->config.bus.delay_us(dev->config.bus.ctx, 1000u);
        }
#endif
    }
    nd_eeprom_async_abort(op);
    return -1;
}
