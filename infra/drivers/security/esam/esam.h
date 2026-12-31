#ifndef ND_INFRA_DRIVERS_SECURITY_ESAM_ESAM_H
#define ND_INFRA_DRIVERS_SECURITY_ESAM_ESAM_H

#include <stdint.h>

#define ND_ESAM_MAX_APDU 2000u

/* The board returns this from a receive callback when the supply collapses. */
#define ND_ESAM_BUS_POWER_DOWN (-2)

typedef struct nd_esam_bus {
    void *ctx;
    /* One SPI byte. rx == NULL discards the reply. Returns 0, or
     * ND_ESAM_BUS_POWER_DOWN. */
    int (*transfer)(void *ctx, uint8_t tx, uint8_t *rx);
    void (*cs)(void *ctx, int high);
    /* Power rail and SPI enable. On also waits for the chip to boot. */
    void (*power)(void *ctx, int on);
    void (*delay_us)(void *ctx, uint32_t us);
} nd_esam_bus_t;

typedef struct {
    nd_esam_bus_t bus;
} nd_esam_config_t;

#define ND_ESAM_STORAGE_SIZE 64
#define ND_ESAM_ASYNC_STORAGE_SIZE 128
#define ND_ESAM_ATTEMPTS 3
#define ND_ESAM_TIMEOUT_POLLS 2000u
#define ND_ESAM_CS_SETTLE_US 120u
#define ND_ESAM_TX_HOLD_US 15u
#define ND_ESAM_CS_HOLD_US 55u
#define ND_ESAM_RETRY_GAP_US 50u

typedef union {
    uint64_t align;
    uint8_t bytes[ND_ESAM_STORAGE_SIZE];
} nd_esam_storage_t;

typedef union {
    uint64_t align;
    uint8_t bytes[ND_ESAM_ASYNC_STORAGE_SIZE];
} nd_esam_async_storage_t;

typedef struct nd_esam nd_esam_t;
typedef struct nd_esam_async nd_esam_async_t;

#if defined(__arm__)
int nd_esam_bus_transfer(const nd_esam_bus_t *bus, uint8_t tx, uint8_t *rx);
void nd_esam_bus_cs(const nd_esam_bus_t *bus, int high);
void nd_esam_bus_power(const nd_esam_bus_t *bus, int on);
void nd_esam_bus_delay_us(const nd_esam_bus_t *bus, uint32_t us);
#endif

nd_esam_t *nd_esam_init(nd_esam_storage_t *storage,
                        const nd_esam_config_t *config);
int nd_esam_power_on(nd_esam_t *dev);
int nd_esam_power_off(nd_esam_t *dev);
/* Compatibility wrapper: drives the byte-step machine to completion. */
int nd_esam_transceive(nd_esam_t *dev, const uint8_t head[4],
                       const uint8_t *tx, uint16_t tx_len,
                       uint8_t *rx, uint16_t rx_capacity,
                       uint16_t *rx_len);

/* One step does at most one SPI byte. step() returns 1 done, 0 pending,
 * -1 failed. The caller advances `now_us` with the LPTIM timebase and may
 * sleep for nd_esam_async_wait_us() between steps. */
nd_esam_async_t *nd_esam_transceive_start(
    nd_esam_t *dev, nd_esam_async_storage_t *storage, const uint8_t head[4],
    const uint8_t *tx, uint16_t tx_len, uint8_t *rx, uint16_t rx_capacity,
    uint16_t *rx_len, uint32_t now_us);
int nd_esam_transceive_step(nd_esam_t *dev, nd_esam_async_t *op,
                            uint32_t now_us);
uint32_t nd_esam_async_wait_us(const nd_esam_async_t *op);
int nd_esam_async_result(const nd_esam_async_t *op);
void nd_esam_async_abort(nd_esam_async_t *op);

/* 1 when the last receive sequence got a frame within two attempts. */
int nd_esam_link_ok(const nd_esam_t *dev);

#endif
