#include "infra/drivers/storage/mx25l3206e/mx25l3206e.h"

#include <stddef.h>
#include <string.h>

#define ND_MX_CMD_WREN 0x06u
#define ND_MX_CMD_RDSR 0x05u
#define ND_MX_CMD_READ 0x03u
#define ND_MX_CMD_PP 0x02u
#define ND_MX_CMD_SE 0x20u
#define ND_MX_CMD_RDID 0x9Fu

#define ND_MX_STATUS_BUSY 0x01u

enum {
    MX_ASYNC_WREN = 0,
    MX_ASYNC_WREN_SETTLE,
    MX_ASYNC_CMD,
    MX_ASYNC_WAIT_READY,
    MX_ASYNC_VERIFY,
    MX_ASYNC_DONE,
    MX_ASYNC_FAILED
};

struct nd_mx25l3206e {
    nd_mx25l3206e_config_t config;
};

struct nd_mx25l3206e_async {
    uint8_t state;
    uint8_t kind; /* 0 program, 1 erase */
    uint32_t addr;
    uint32_t end;
    const uint8_t *buf;
    uint16_t len;
    uint16_t chunk;
    uint16_t offset;
    uint32_t deadline_ms;
    uint8_t cmd[4];
    uint8_t probe[ND_MX25L3206E_VERIFY_CHUNK];
};

_Static_assert(sizeof(struct nd_mx25l3206e) <= sizeof(nd_mx25l3206e_storage_t),
               "mx25l3206e storage too small");
_Static_assert(sizeof(struct nd_mx25l3206e_async)
                   <= sizeof(nd_mx25l3206e_async_storage_t),
               "mx25l3206e async storage too small");

static int in_range(const nd_mx25l3206e_t *dev, uint32_t addr, uint32_t len)
{
    return dev != NULL && addr <= dev->config.size
           && len <= dev->config.size - addr;
}

#if defined(__arm__)
__attribute__((weak, noinline)) int nd_mx25l3206e_bus_select(const nd_mx25l3206e_bus_t *bus, int active)
{
    return bus->select(bus->ctx, active);
}
__attribute__((weak, noinline)) int nd_mx25l3206e_bus_transfer(const nd_mx25l3206e_bus_t *bus,
                                                               const uint8_t *tx, uint16_t tx_len,
                                                               uint8_t *rx, uint16_t rx_len)
{
    return bus->transfer(bus->ctx, tx, tx_len, rx, rx_len);
}
__attribute__((weak, noinline)) void nd_mx25l3206e_bus_delay_us(const nd_mx25l3206e_bus_t *bus, uint32_t us)
{
    if (bus->delay_us != NULL) {
        bus->delay_us(bus->ctx, us);
    }
}
#endif

static int select_chip(nd_mx25l3206e_t *dev, int active)
{
#if defined(__arm__)
    return nd_mx25l3206e_bus_select(&dev->config.bus, active);
#else
    return dev->config.bus.select(dev->config.bus.ctx, active);
#endif
}

static int transfer(nd_mx25l3206e_t *dev, const uint8_t *tx, uint16_t tx_len,
                    uint8_t *rx, uint16_t rx_len)
{
#if defined(__arm__)
    return nd_mx25l3206e_bus_transfer(&dev->config.bus, tx, tx_len, rx, rx_len);
#else
    return dev->config.bus.transfer(dev->config.bus.ctx, tx, tx_len, rx, rx_len);
#endif
}

static int command(nd_mx25l3206e_t *dev, const uint8_t *tx, uint16_t tx_len,
                   uint8_t *rx, uint16_t rx_len)
{
    int result;

    if (select_chip(dev, 1) != 0) {
        return -1;
    }
    result = transfer(dev, tx, tx_len, rx, rx_len);
    if (select_chip(dev, 0) != 0) {
        result = -1;
    }
    return result;
}

static void address_command(uint8_t out[4], uint8_t opcode, uint32_t addr)
{
    out[0] = opcode;
    out[1] = (uint8_t)(addr >> 16);
    out[2] = (uint8_t)(addr >> 8);
    out[3] = (uint8_t)addr;
}

static int status_idle(nd_mx25l3206e_t *dev)
{
    uint8_t opcode = ND_MX_CMD_RDSR;
    uint8_t status = 0xFFu;

    if (command(dev, &opcode, 1, &status, 1) != 0) {
        return 0;
    }
    return (status & ND_MX_STATUS_BUSY) == 0;
}

static int status_ready(nd_mx25l3206e_t *dev)
{
    /* Two consecutive idle reads keep the legacy debounce. */
    return status_idle(dev) && status_idle(dev);
}

static int write_enable(nd_mx25l3206e_t *dev)
{
    uint8_t opcode = ND_MX_CMD_WREN;

    return command(dev, &opcode, 1, NULL, 0);
}

nd_mx25l3206e_t *nd_mx25l3206e_init(nd_mx25l3206e_storage_t *storage,
                                    const nd_mx25l3206e_config_t *config)
{
    struct nd_mx25l3206e *dev = (struct nd_mx25l3206e *)storage;

#if defined(__arm__)
    if (dev == NULL || config == NULL || config->size == 0) {
        return NULL;
    }
#else
    if (dev == NULL || config == NULL || config->bus.select == NULL
        || config->bus.transfer == NULL || config->size == 0) {
        return NULL;
    }
#endif
    dev->config = *config;
    return dev;
}

int nd_mx25l3206e_read_id(nd_mx25l3206e_t *dev, uint8_t id[3])
{
    uint8_t opcode = ND_MX_CMD_RDID;

    if (dev == NULL || id == NULL) {
        return -1;
    }
    return command(dev, &opcode, 1, id, 3);
}

int nd_mx25l3206e_read(nd_mx25l3206e_t *dev, uint32_t addr, uint8_t *buf,
                       uint16_t len)
{
    uint8_t cmd[4];

    if (buf == NULL || !in_range(dev, addr, len)) {
        return -1;
    }
    address_command(cmd, ND_MX_CMD_READ, addr);
    return command(dev, cmd, 4, buf, len);
}

static int async_expired(uint32_t now_ms, uint32_t deadline_ms)
{
    return (int32_t)(now_ms - deadline_ms) >= 0;
}

nd_mx25l3206e_async_t *nd_mx25l3206e_write_start(
    nd_mx25l3206e_t *dev, nd_mx25l3206e_async_storage_t *storage,
    uint32_t addr, const uint8_t *buf, uint16_t len, uint32_t now_ms)
{
    struct nd_mx25l3206e_async *op =
        (struct nd_mx25l3206e_async *)storage;

    (void)now_ms;
    if (storage == NULL || buf == NULL || !in_range(dev, addr, len)) {
        return NULL;
    }
    op->state = MX_ASYNC_WREN;
    op->kind = 0u;
    op->addr = addr;
    op->end = addr + len;
    op->buf = buf;
    op->len = len;
    op->chunk = 0u;
    op->offset = 0u;
    op->deadline_ms = 0u;
    if (len == 0u) {
        op->state = MX_ASYNC_DONE;
    }
    return op;
}

nd_mx25l3206e_async_t *nd_mx25l3206e_erase_start(
    nd_mx25l3206e_t *dev, nd_mx25l3206e_async_storage_t *storage,
    uint32_t addr, uint32_t len, uint32_t now_ms)
{
    struct nd_mx25l3206e_async *op =
        (struct nd_mx25l3206e_async *)storage;

    (void)now_ms;
    if (storage == NULL || len == 0u || !in_range(dev, addr, len)) {
        return NULL;
    }
    op->state = MX_ASYNC_WREN;
    op->kind = 1u;
    op->addr = addr & ~(ND_MX25L3206E_SECTOR_SIZE - 1u);
    op->end = addr + len;
    op->buf = NULL;
    op->len = 0u;
    op->chunk = 0u;
    op->offset = 0u;
    op->deadline_ms = 0u;
    return op;
}

static int async_send_program(nd_mx25l3206e_t *dev,
                              struct nd_mx25l3206e_async *op, uint32_t now_ms)
{
    int result;

    op->chunk = (uint16_t)(ND_MX25L3206E_PAGE_SIZE
                           - (op->addr & (ND_MX25L3206E_PAGE_SIZE - 1u)));
    if (op->chunk > op->len) {
        op->chunk = op->len;
    }
    address_command(op->cmd, ND_MX_CMD_PP, op->addr);
    if (select_chip(dev, 1) != 0) {
        return -1;
    }
    result = transfer(dev, op->cmd, 4, NULL, 0);
    if (result == 0) {
        result = transfer(dev, op->buf, op->chunk, NULL, 0);
    }
    if (select_chip(dev, 0) != 0) {
        result = -1;
    }
    if (result != 0) {
        return -1;
    }
    op->offset = 0u;
    op->deadline_ms = now_ms + ND_MX25L3206E_PAGE_TIMEOUT_MS;
    return 0;
}

static int async_send_erase(nd_mx25l3206e_t *dev,
                            struct nd_mx25l3206e_async *op, uint32_t now_ms)
{
    address_command(op->cmd, ND_MX_CMD_SE, op->addr);
    if (command(dev, op->cmd, 4, NULL, 0) != 0) {
        return -1;
    }
    op->deadline_ms = now_ms + ND_MX25L3206E_ERASE_TIMEOUT_MS;
    return 0;
}

static int async_verify_chunk(nd_mx25l3206e_t *dev,
                              struct nd_mx25l3206e_async *op)
{
    uint16_t chunk = (uint16_t)(op->chunk - op->offset);

    if (chunk > ND_MX25L3206E_VERIFY_CHUNK) {
        chunk = ND_MX25L3206E_VERIFY_CHUNK;
    }
    if (nd_mx25l3206e_read(dev, op->addr + op->offset, op->probe,
                           chunk) != 0) {
        return -1;
    }
    if (memcmp(op->probe, op->buf + op->offset, chunk) != 0) {
        return -1;
    }
    op->offset = (uint16_t)(op->offset + chunk);
    return 0;
}

int nd_mx25l3206e_async_step(nd_mx25l3206e_t *dev, nd_mx25l3206e_async_t *op,
                             uint32_t now_ms)
{
    if (dev == NULL || op == NULL) {
        return -1;
    }
    switch (op->state) {
    case MX_ASYNC_WREN:
        if (write_enable(dev) != 0) {
            op->state = MX_ASYNC_FAILED;
            return -1;
        }
        op->deadline_ms = now_ms + ND_MX25L3206E_WREN_SETTLE_MS;
        op->state = MX_ASYNC_WREN_SETTLE;
        return 0;

    case MX_ASYNC_WREN_SETTLE:
        if (!async_expired(now_ms, op->deadline_ms)) {
            return 0;
        }
        op->state = MX_ASYNC_CMD;
        return 0;

    case MX_ASYNC_CMD:
        if ((op->kind == 0u ? async_send_program(dev, op, now_ms)
                            : async_send_erase(dev, op, now_ms))
            != 0) {
            op->state = MX_ASYNC_FAILED;
            return -1;
        }
        op->state = MX_ASYNC_WAIT_READY;
        return 0;

    case MX_ASYNC_WAIT_READY:
        if (status_ready(dev)) {
            if (op->kind != 0u) {
                op->addr += ND_MX25L3206E_SECTOR_SIZE;
                if (op->addr >= op->end) {
                    op->state = MX_ASYNC_DONE;
                    return 1;
                }
                op->state = MX_ASYNC_WREN;
                return 0;
            }
            op->offset = 0u;
            op->state = MX_ASYNC_VERIFY;
            return 0;
        }
        if (async_expired(now_ms, op->deadline_ms)) {
            op->state = MX_ASYNC_FAILED;
            return -1;
        }
        return 0;

    case MX_ASYNC_VERIFY:
        if (async_verify_chunk(dev, op) != 0) {
            op->state = MX_ASYNC_FAILED;
            return -1;
        }
        if (op->offset < op->chunk) {
            return 0;
        }
        op->addr += op->chunk;
        op->buf += op->chunk;
        op->len = (uint16_t)(op->len - op->chunk);
        if (op->len == 0u) {
            op->state = MX_ASYNC_DONE;
            return 1;
        }
        op->state = MX_ASYNC_WREN;
        return 0;

    case MX_ASYNC_DONE:
        return 1;
    case MX_ASYNC_FAILED:
    default:
        return -1;
    }
}

int nd_mx25l3206e_async_waiting(const nd_mx25l3206e_async_t *op)
{
    return op != NULL
           && (op->state == MX_ASYNC_WREN_SETTLE
               || op->state == MX_ASYNC_WAIT_READY);
}

void nd_mx25l3206e_async_abort(nd_mx25l3206e_async_t *op)
{
    if (op != NULL) {
        op->state = MX_ASYNC_FAILED;
    }
}

static int mx_delay_wait(nd_mx25l3206e_t *dev, uint32_t timeout_ms)
{
    for (uint32_t ms = 0u; ; ms++) {
        if (status_ready(dev)) return 0;
        if (ms >= timeout_ms) return -1;
#if defined(__arm__)
        nd_mx25l3206e_bus_delay_us(&dev->config.bus, 1000u);
#else
        if (dev->config.bus.delay_us != NULL) {
            dev->config.bus.delay_us(dev->config.bus.ctx, 1000u);
        }
#endif
    }
}

static int mx_wren_settle(nd_mx25l3206e_t *dev)
{
    if (write_enable(dev) != 0) return -1;
#if defined(__arm__)
    for (uint32_t i = 0u; i < ND_MX25L3206E_WREN_SETTLE_MS; i++) {
        nd_mx25l3206e_bus_delay_us(&dev->config.bus, 1000u);
    }
#else
    if (dev->config.bus.delay_us != NULL) {
        for (uint32_t i = 0u; i < ND_MX25L3206E_WREN_SETTLE_MS; i++) {
            dev->config.bus.delay_us(dev->config.bus.ctx, 1000u);
        }
    }
#endif
    return 0;
}

int nd_mx25l3206e_write(nd_mx25l3206e_t *dev, uint32_t addr,
                        const uint8_t *buf, uint16_t len)
{
    uint8_t cmd[4];
    uint8_t probe[ND_MX25L3206E_VERIFY_CHUNK];

    if (buf == NULL || !in_range(dev, addr, len)) return -1;
    while (len != 0u) {
        uint16_t chunk = (uint16_t)(ND_MX25L3206E_PAGE_SIZE
                                    - (addr & (ND_MX25L3206E_PAGE_SIZE - 1u)));
        int result;
        if (chunk > len) chunk = len;
        if (mx_wren_settle(dev) != 0) return -1;
        address_command(cmd, ND_MX_CMD_PP, addr);
        if (select_chip(dev, 1) != 0) return -1;
        result = transfer(dev, cmd, 4, NULL, 0);
        if (result == 0) result = transfer(dev, buf, chunk, NULL, 0);
        if (select_chip(dev, 0) != 0) result = -1;
        if (result != 0 || mx_delay_wait(dev, ND_MX25L3206E_PAGE_TIMEOUT_MS) != 0) {
            return -1;
        }
        for (uint16_t off = 0u; off < chunk; ) {
            uint16_t v = (uint16_t)(chunk - off);
            if (v > ND_MX25L3206E_VERIFY_CHUNK) v = ND_MX25L3206E_VERIFY_CHUNK;
            if (nd_mx25l3206e_read(dev, addr + off, probe, v) != 0
                || memcmp(probe, buf + off, v) != 0) {
                return -1;
            }
            off = (uint16_t)(off + v);
        }
        addr += chunk;
        buf += chunk;
        len = (uint16_t)(len - chunk);
    }
    return 0;
}

int nd_mx25l3206e_erase(nd_mx25l3206e_t *dev, uint32_t addr, uint32_t len)
{
    uint8_t cmd[4];
    uint32_t end;

    if (len == 0u || !in_range(dev, addr, len)) return -1;
    end = addr + len;
    addr &= ~(ND_MX25L3206E_SECTOR_SIZE - 1u);
    while (addr < end) {
        if (mx_wren_settle(dev) != 0) return -1;
        address_command(cmd, ND_MX_CMD_SE, addr);
        if (command(dev, cmd, 4, NULL, 0) != 0
            || mx_delay_wait(dev, ND_MX25L3206E_ERASE_TIMEOUT_MS) != 0) {
            return -1;
        }
        addr += ND_MX25L3206E_SECTOR_SIZE;
    }
    return 0;
}
