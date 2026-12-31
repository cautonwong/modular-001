#include "infra/drivers/security/esam/esam.h"

#include <stddef.h>

#define ND_ESAM_REPLY_HEADER 0x90u
#define ND_ESAM_REPLY_HEADER_LOW 0x00u

enum {
    ESAM_ASYNC_CS_SETTLE = 0,
    ESAM_ASYNC_SEND,
    ESAM_ASYNC_TX_HOLD,
    ESAM_ASYNC_CS_HIGH_HOLD,
    ESAM_ASYNC_ATTEMPT_CS,
    ESAM_ASYNC_WAIT_OR_SKIP,
    ESAM_ASYNC_WAIT,
    ESAM_ASYNC_HEADER,
    ESAM_ASYNC_BODY,
    ESAM_ASYNC_LRC,
    ESAM_ASYNC_ATTEMPT_END,
    ESAM_ASYNC_RETRY_GAP,
    ESAM_ASYNC_DONE,
    ESAM_ASYNC_FAILED
};

struct nd_esam {
    nd_esam_config_t config;
    uint8_t link_ok;
};

struct nd_esam_async {
    uint8_t state;
    uint8_t attempt;
    uint8_t busy;
    uint8_t err;
    uint8_t power_down;
    uint8_t lrc;
    uint8_t header[4];
    uint16_t header_index;
    uint16_t body_index;
    uint16_t count;
    uint16_t polls;
    uint16_t send_index;
    uint16_t tx_len;
    uint16_t rx_capacity;
    uint32_t wait_until_us;
    const uint8_t *head;
    const uint8_t *tx;
    uint8_t *rx;
    uint16_t *rx_len;
};

_Static_assert(sizeof(struct nd_esam) <= sizeof(nd_esam_storage_t),
               "esam storage too small");
_Static_assert(sizeof(struct nd_esam_async) <= sizeof(nd_esam_async_storage_t),
               "esam async storage too small");

#if defined(__arm__)
__attribute__((weak, noinline)) int nd_esam_bus_transfer(const nd_esam_bus_t *bus, uint8_t tx, uint8_t *rx)
{
    return bus->transfer(bus->ctx, tx, rx);
}
__attribute__((weak, noinline)) void nd_esam_bus_cs(const nd_esam_bus_t *bus, int high)
{
    bus->cs(bus->ctx, high);
}
__attribute__((weak, noinline)) void nd_esam_bus_power(const nd_esam_bus_t *bus, int on)
{
    bus->power(bus->ctx, on);
}
__attribute__((weak, noinline)) void nd_esam_bus_delay_us(const nd_esam_bus_t *bus, uint32_t us)
{
    if (bus->delay_us != NULL) {
        bus->delay_us(bus->ctx, us);
    }
}
#endif

static void bus_delay(nd_esam_t *dev, uint32_t us)
{
#if defined(__arm__)
    nd_esam_bus_delay_us(&dev->config.bus, us);
#else
    if (dev->config.bus.delay_us != NULL) {
        dev->config.bus.delay_us(dev->config.bus.ctx, us);
    }
#endif
}

static void chip_select(nd_esam_t *dev, int high)
{
#if defined(__arm__)
    nd_esam_bus_cs(&dev->config.bus, high);
#else
    dev->config.bus.cs(dev->config.bus.ctx, high);
#endif
}

static int send_byte(nd_esam_t *dev, uint8_t byte)
{
#if defined(__arm__)
    return nd_esam_bus_transfer(&dev->config.bus, byte, NULL);
#else
    return dev->config.bus.transfer(dev->config.bus.ctx, byte, NULL);
#endif
}

static int receive_byte(nd_esam_t *dev, uint8_t *byte)
{
#if defined(__arm__)
    return nd_esam_bus_transfer(&dev->config.bus, 0, byte);
#else
    return dev->config.bus.transfer(dev->config.bus.ctx, 0, byte);
#endif
}

static uint32_t async_wait_constant(const struct nd_esam_async *op)
{
    switch (op->state) {
    case ESAM_ASYNC_CS_SETTLE:
    case ESAM_ASYNC_ATTEMPT_CS:
        return ND_ESAM_CS_SETTLE_US;
    case ESAM_ASYNC_TX_HOLD:
        return ND_ESAM_TX_HOLD_US;
    case ESAM_ASYNC_CS_HIGH_HOLD:
        return ND_ESAM_CS_HOLD_US;
    case ESAM_ASYNC_RETRY_GAP:
        return ND_ESAM_RETRY_GAP_US;
    default:
        return 0u;
    }
}

nd_esam_t *nd_esam_init(nd_esam_storage_t *storage,
                        const nd_esam_config_t *config)
{
    struct nd_esam *dev = (struct nd_esam *)storage;

#if defined(__arm__)
    if (dev == NULL || config == NULL) {
        return NULL;
    }
#else
    if (dev == NULL || config == NULL || config->bus.transfer == NULL
        || config->bus.cs == NULL || config->bus.power == NULL) {
        return NULL;
    }
#endif
    dev->config = *config;
    dev->link_ok = 1;
    return dev;
}

int nd_esam_power_on(nd_esam_t *dev)
{
    if (dev == NULL) {
        return -1;
    }
    chip_select(dev, 1);
#if defined(__arm__)
    nd_esam_bus_power(&dev->config.bus, 1);
#else
    dev->config.bus.power(dev->config.bus.ctx, 1);
#endif
    return 0;
}

int nd_esam_power_off(nd_esam_t *dev)
{
    if (dev == NULL) {
        return -1;
    }
#if defined(__arm__)
    nd_esam_bus_power(&dev->config.bus, 0);
#else
    dev->config.bus.power(dev->config.bus.ctx, 0);
#endif
    return 0;
}

nd_esam_async_t *nd_esam_transceive_start(
    nd_esam_t *dev, nd_esam_async_storage_t *storage, const uint8_t head[4],
    const uint8_t *tx, uint16_t tx_len, uint8_t *rx, uint16_t rx_capacity,
    uint16_t *rx_len, uint32_t now_us)
{
    struct nd_esam_async *op = (struct nd_esam_async *)storage;
    uint16_t index;
    uint8_t lrc;

    if (dev == NULL || storage == NULL || head == NULL || rx == NULL
        || rx_len == NULL || (tx == NULL && tx_len != 0u)) {
        return NULL;
    }
    op->state = ESAM_ASYNC_CS_SETTLE;
    op->attempt = 0u;
    op->busy = 0u;
    op->err = 1u;
    op->power_down = 0u;
    op->header_index = 0u;
    op->body_index = 0u;
    op->count = 0u;
    op->polls = 0u;
    op->send_index = 0u;
    op->tx_len = tx_len;
    op->head = head;
    op->tx = tx;
    op->rx = rx;
    op->rx_capacity = rx_capacity;
    op->rx_len = rx_len;
    op->wait_until_us = now_us + ND_ESAM_CS_SETTLE_US;
    lrc = (uint8_t)(head[0] ^ head[1] ^ head[2] ^ head[3]);
    lrc = (uint8_t)(lrc ^ (uint8_t)(tx_len >> 8));
    lrc = (uint8_t)(lrc ^ (uint8_t)tx_len);
    for (index = 0u; index < tx_len; index++) {
        lrc = (uint8_t)(lrc ^ tx[index]);
    }
    op->lrc = (uint8_t)~lrc;
    chip_select(dev, 0);
    return op;
}

static uint8_t send_value(const struct nd_esam_async *op)
{
    if (op->send_index == 0u) {
        return 0x55u;
    }
    if (op->send_index <= 4u) {
        return op->head[op->send_index - 1u];
    }
    if (op->send_index == 5u) {
        return (uint8_t)(op->tx_len >> 8);
    }
    if (op->send_index == 6u) {
        return (uint8_t)op->tx_len;
    }
    if (op->send_index <= 6u + op->tx_len) {
        return op->tx[op->send_index - 7u];
    }
    return op->lrc;
}

int nd_esam_transceive_step(nd_esam_t *dev, nd_esam_async_t *op,
                            uint32_t now_us)
{
    uint16_t send_total;
    int result;
    uint8_t byte;

    if (dev == NULL || op == NULL) {
        return -1;
    }
    if ((int32_t)(now_us - op->wait_until_us) < 0) {
        return 0;
    }
    switch (op->state) {
    case ESAM_ASYNC_CS_SETTLE:
        op->state = ESAM_ASYNC_SEND;
        return 0;

    case ESAM_ASYNC_SEND:
        if (send_byte(dev, send_value(op)) != 0) {
            op->state = ESAM_ASYNC_FAILED;
            return -1;
        }
        op->send_index++;
        send_total = (uint16_t)(8u + op->tx_len);
        if (op->send_index >= send_total) {
            op->wait_until_us = now_us + ND_ESAM_TX_HOLD_US;
            op->state = ESAM_ASYNC_TX_HOLD;
        }
        return 0;

    case ESAM_ASYNC_TX_HOLD:
        chip_select(dev, 1);
        op->wait_until_us = now_us + ND_ESAM_CS_HOLD_US;
        op->state = ESAM_ASYNC_CS_HIGH_HOLD;
        return 0;

    case ESAM_ASYNC_CS_HIGH_HOLD:
        op->state = ESAM_ASYNC_ATTEMPT_CS;
        return 0;

    case ESAM_ASYNC_ATTEMPT_CS:
        op->busy = 0u;
        chip_select(dev, 0);
        op->polls = ND_ESAM_TIMEOUT_POLLS;
        op->wait_until_us = now_us + ND_ESAM_CS_SETTLE_US;
        op->state = ESAM_ASYNC_WAIT_OR_SKIP;
        return 0;

    case ESAM_ASYNC_WAIT_OR_SKIP:
        /* The legacy receive loop kept `busy` across attempts; after a frame
         * header it no longer polls and the next attempts skip straight to
         * the retry gap. Preserve that. */
        op->state = op->busy == 0x55u ? ESAM_ASYNC_ATTEMPT_END
                                      : ESAM_ASYNC_WAIT;
        return 0;

    case ESAM_ASYNC_WAIT:
        if (op->polls == 0u) {
            op->state = ESAM_ASYNC_ATTEMPT_END;
            return 0;
        }
        op->polls--;
        result = receive_byte(dev, &byte);
        if (result == ND_ESAM_BUS_POWER_DOWN) {
            op->power_down = 1u;
            op->state = ESAM_ASYNC_DONE;
            return 1;
        }
        if (result != 0) {
            op->state = ESAM_ASYNC_FAILED;
            return -1;
        }
        if (byte == 0x55u) {
            op->busy = 0x55u;
            op->header_index = 0u;
            op->state = ESAM_ASYNC_HEADER;
        }
        return 0;

    case ESAM_ASYNC_HEADER:
        result = receive_byte(dev, &byte);
        if (result == ND_ESAM_BUS_POWER_DOWN) {
            op->power_down = 1u;
            op->state = ESAM_ASYNC_DONE;
            return 1;
        }
        if (result != 0) {
            op->state = ESAM_ASYNC_FAILED;
            return -1;
        }
        op->header[op->header_index++] = byte;
        if (op->header_index < 4u) {
            return 0;
        }
        if (op->header[0] != ND_ESAM_REPLY_HEADER
            || op->header[1] != ND_ESAM_REPLY_HEADER_LOW) {
            op->err = 1u;
            op->state = ESAM_ASYNC_ATTEMPT_END;
            return 0;
        }
        op->lrc = (uint8_t)(op->header[0] ^ op->header[1] ^ op->header[2]
                            ^ op->header[3]);
        op->count = (uint16_t)(((uint16_t)op->header[2] << 8)
                               | op->header[3]);
        if ((op->count > ND_ESAM_MAX_APDU)
            || (op->count > op->rx_capacity)) {
            op->err = 1u;
            op->state = ESAM_ASYNC_ATTEMPT_END;
            return 0;
        }
        *op->rx_len = op->count;
        op->body_index = 0u;
        op->state = op->count == 0u ? ESAM_ASYNC_LRC : ESAM_ASYNC_BODY;
        return 0;

    case ESAM_ASYNC_BODY:
        result = receive_byte(dev, &byte);
        if (result == ND_ESAM_BUS_POWER_DOWN) {
            op->power_down = 1u;
            op->state = ESAM_ASYNC_DONE;
            return 1;
        }
        if (result != 0) {
            op->state = ESAM_ASYNC_FAILED;
            return -1;
        }
        op->rx[op->body_index++] = byte;
        op->lrc = (uint8_t)(op->lrc ^ byte);
        if (op->body_index >= op->count) {
            op->state = ESAM_ASYNC_LRC;
        }
        return 0;

    case ESAM_ASYNC_LRC:
        result = receive_byte(dev, &byte);
        if (result == ND_ESAM_BUS_POWER_DOWN) {
            op->power_down = 1u;
            op->state = ESAM_ASYNC_DONE;
            return 1;
        }
        if (result != 0) {
            op->state = ESAM_ASYNC_FAILED;
            return -1;
        }
        op->err = (uint8_t)((uint8_t)~op->lrc != byte);
        op->state = ESAM_ASYNC_ATTEMPT_END;
        return 0;

    case ESAM_ASYNC_ATTEMPT_END:
        chip_select(dev, 1);
        op->wait_until_us = now_us + ND_ESAM_RETRY_GAP_US;
        op->state = ESAM_ASYNC_RETRY_GAP;
        return 0;

    case ESAM_ASYNC_RETRY_GAP:
        dev->link_ok = (uint8_t)(op->attempt + 1u < ND_ESAM_ATTEMPTS);
        if (op->err == 0u) {
            op->state = ESAM_ASYNC_DONE;
            return 1;
        }
        op->attempt++;
        if (op->attempt >= ND_ESAM_ATTEMPTS) {
            op->state = ESAM_ASYNC_DONE;
            return 1;
        }
        op->state = ESAM_ASYNC_ATTEMPT_CS;
        return 0;

    case ESAM_ASYNC_DONE:
        return 1;
    case ESAM_ASYNC_FAILED:
    default:
        return -1;
    }
}

uint32_t nd_esam_async_wait_us(const nd_esam_async_t *op)
{
    return op != NULL ? async_wait_constant(op) : 0u;
}

int nd_esam_async_result(const nd_esam_async_t *op)
{
    if (op == NULL || op->power_down != 0u || op->err != 0u) {
        return 0;
    }
    return (int)(((uint16_t)op->header[0] << 8) | op->header[1]);
}

void nd_esam_async_abort(nd_esam_async_t *op)
{
    if (op != NULL) {
        op->state = ESAM_ASYNC_FAILED;
    }
}

int nd_esam_transceive(nd_esam_t *dev, const uint8_t head[4],
                       const uint8_t *tx, uint16_t tx_len,
                       uint8_t *rx, uint16_t rx_capacity, uint16_t *rx_len)
{
    uint8_t hdr[4];
    uint8_t lrc, byte, busy = 0u, err = 1u;
    uint16_t i, count;
    int r;

    if (dev == NULL || head == NULL || rx == NULL || rx_len == NULL
        || (tx == NULL && tx_len != 0u)) {
        return 0;
    }
    lrc = (uint8_t)(head[0] ^ head[1] ^ head[2] ^ head[3]
                    ^ (uint8_t)(tx_len >> 8) ^ (uint8_t)tx_len);
    for (i = 0u; i < tx_len; i++) {
        lrc ^= tx[i];
    }
    lrc = (uint8_t)~lrc;

    chip_select(dev, 0);
    bus_delay(dev, ND_ESAM_CS_SETTLE_US);
    if (send_byte(dev, 0x55u) != 0) return 0;
    for (i = 0u; i < 4u; i++) {
        if (send_byte(dev, head[i]) != 0) return 0;
    }
    if (send_byte(dev, (uint8_t)(tx_len >> 8)) != 0
        || send_byte(dev, (uint8_t)tx_len) != 0) {
        return 0;
    }
    for (i = 0u; i < tx_len; i++) {
        if (send_byte(dev, tx[i]) != 0) return 0;
    }
    if (send_byte(dev, lrc) != 0) return 0;
    bus_delay(dev, ND_ESAM_TX_HOLD_US);
    chip_select(dev, 1);
    bus_delay(dev, ND_ESAM_CS_HOLD_US);

    for (uint8_t attempt = 0u; attempt < ND_ESAM_ATTEMPTS; attempt++) {
        busy = 0u;
        chip_select(dev, 0);
        bus_delay(dev, ND_ESAM_CS_SETTLE_US);
        if (busy != 0x55u) {
            for (uint32_t polls = 0u; polls < ND_ESAM_TIMEOUT_POLLS; polls++) {
                r = receive_byte(dev, &byte);
                if (r != 0) return 0;
                if (byte == 0x55u) {
                    busy = 0x55u;
                    break;
                }
            }
        }
        if (busy == 0x55u) {
            for (i = 0u; i < 4u; i++) {
                if (receive_byte(dev, &hdr[i]) != 0) return 0;
            }
            if (hdr[0] == ND_ESAM_REPLY_HEADER
                && hdr[1] == ND_ESAM_REPLY_HEADER_LOW) {
                lrc = (uint8_t)(hdr[0] ^ hdr[1] ^ hdr[2] ^ hdr[3]);
                count = (uint16_t)(((uint16_t)hdr[2] << 8) | hdr[3]);
                if (count <= ND_ESAM_MAX_APDU && count <= rx_capacity) {
                    *rx_len = count;
                    for (i = 0u; i < count; i++) {
                        if (receive_byte(dev, &rx[i]) != 0) return 0;
                        lrc ^= rx[i];
                    }
                    if (receive_byte(dev, &byte) != 0) return 0;
                    err = (uint8_t)((uint8_t)~lrc != byte);
                } else {
                    err = 1u;
                }
            } else {
                err = 1u;
            }
        }
        chip_select(dev, 1);
        bus_delay(dev, ND_ESAM_RETRY_GAP_US);
        dev->link_ok = (uint8_t)(attempt + 1u < ND_ESAM_ATTEMPTS);
        if (err == 0u) {
            return (int)(((uint16_t)hdr[0] << 8) | hdr[1]);
        }
    }
    return 0;
}

int nd_esam_link_ok(const nd_esam_t *dev)
{
    return dev != NULL ? dev->link_ok : 0;
}
