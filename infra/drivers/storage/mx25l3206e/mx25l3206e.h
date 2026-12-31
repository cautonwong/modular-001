#ifndef ND_INFRA_DRIVERS_STORAGE_MX25L3206E_MX25L3206E_H
#define ND_INFRA_DRIVERS_STORAGE_MX25L3206E_MX25L3206E_H

#include <stdint.h>

#define ND_MX25L3206E_PAGE_SIZE 256u
#define ND_MX25L3206E_SECTOR_SIZE 4096u
/* Datasheet capacity: 32 Mbit. The board asserts its flash size equals it. */
#define ND_MX25L3206E_CAPACITY_BYTES 0x400000u

/* The bus is injected by the board. select(1) drives chip select low for one
 * command; transfer sends tx bytes and then receives rx bytes in that window. */
typedef struct nd_mx25l3206e_bus {
    void *ctx;
    int (*select)(void *ctx, int active);
    int (*transfer)(void *ctx, const uint8_t *tx, uint16_t tx_len,
                    uint8_t *rx, uint16_t rx_len);
    void (*delay_us)(void *ctx, uint32_t us);
} nd_mx25l3206e_bus_t;

typedef struct {
    nd_mx25l3206e_bus_t bus;
    uint32_t size;
} nd_mx25l3206e_config_t;

#define ND_MX25L3206E_STORAGE_SIZE 64
/* Struct nd_mx25l3206e_async is 64 B on 32-bit and 72 B on 64-bit hosts; the
 * static assert in mx25l3206e.c guards growth. The old 160 reserved headroom
 * the stack gate charged to every synchronous write. */
#define ND_MX25L3206E_ASYNC_STORAGE_SIZE 72
#define ND_MX25L3206E_WREN_SETTLE_MS 1u
#define ND_MX25L3206E_PAGE_TIMEOUT_MS 100u
#define ND_MX25L3206E_ERASE_TIMEOUT_MS 2000u
#define ND_MX25L3206E_VERIFY_CHUNK 32u

typedef union {
    uint64_t align;
    uint8_t bytes[ND_MX25L3206E_STORAGE_SIZE];
} nd_mx25l3206e_storage_t;

typedef union {
    uint64_t align;
    uint8_t bytes[ND_MX25L3206E_ASYNC_STORAGE_SIZE];
} nd_mx25l3206e_async_storage_t;

typedef struct nd_mx25l3206e nd_mx25l3206e_t;
typedef struct nd_mx25l3206e_async nd_mx25l3206e_async_t;

#if defined(__arm__)
int nd_mx25l3206e_bus_select(const nd_mx25l3206e_bus_t *bus, int active);
int nd_mx25l3206e_bus_transfer(const nd_mx25l3206e_bus_t *bus,
                               const uint8_t *tx, uint16_t tx_len,
                               uint8_t *rx, uint16_t rx_len);
void nd_mx25l3206e_bus_delay_us(const nd_mx25l3206e_bus_t *bus, uint32_t us);
#endif

nd_mx25l3206e_t *nd_mx25l3206e_init(nd_mx25l3206e_storage_t *storage,
                                    const nd_mx25l3206e_config_t *config);
int nd_mx25l3206e_read_id(nd_mx25l3206e_t *dev, uint8_t id[3]);
int nd_mx25l3206e_read(nd_mx25l3206e_t *dev, uint32_t addr, uint8_t *buf,
                       uint16_t len);
/* Compatibility wrappers: drive the async machine to completion. */
int nd_mx25l3206e_write(nd_mx25l3206e_t *dev, uint32_t addr,
                        const uint8_t *buf, uint16_t len);
int nd_mx25l3206e_erase(nd_mx25l3206e_t *dev, uint32_t addr, uint32_t len);

/* The step machine never polls inside a call: one call performs one logical
 * status check, one 32-byte verify, or one command. step() returns
 * 1 done, 0 pending, -1 failed. The deadline is wrap-safe on the millisecond
 * LPTIM timebase. */
nd_mx25l3206e_async_t *nd_mx25l3206e_write_start(
    nd_mx25l3206e_t *dev, nd_mx25l3206e_async_storage_t *storage,
    uint32_t addr, const uint8_t *buf, uint16_t len, uint32_t now_ms);
nd_mx25l3206e_async_t *nd_mx25l3206e_erase_start(
    nd_mx25l3206e_t *dev, nd_mx25l3206e_async_storage_t *storage,
    uint32_t addr, uint32_t len, uint32_t now_ms);
int nd_mx25l3206e_async_step(nd_mx25l3206e_t *dev, nd_mx25l3206e_async_t *op,
                             uint32_t now_ms);
int nd_mx25l3206e_async_waiting(const nd_mx25l3206e_async_t *op);
void nd_mx25l3206e_async_abort(nd_mx25l3206e_async_t *op);

#endif
