#ifndef ND_INFRA_DRIVERS_STORAGE_EEPROM_EEPROM_H
#define ND_INFRA_DRIVERS_STORAGE_EEPROM_EEPROM_H

#include <stdint.h>

/* The bus is injected by the board. The driver knows registers and pages,
 * never pins, SoC headers or the legacy device model. */
typedef struct nd_eeprom_bus {
    void *ctx;
    int (*write)(void *ctx, uint8_t device, uint16_t addr,
                 const uint8_t *buf, uint16_t len);
    int (*read)(void *ctx, uint8_t device, uint16_t addr,
                uint8_t *buf, uint16_t len);
    void (*delay_us)(void *ctx, uint32_t us);
} nd_eeprom_bus_t;

typedef struct {
    nd_eeprom_bus_t bus;
    uint8_t device_address;
    uint16_t page_size;
    uint32_t size;
    /* 0 selects the legacy datasheet value. */
    uint8_t page_write_ms;
} nd_eeprom_config_t;

#define ND_EEPROM_STORAGE_SIZE 64
#define ND_EEPROM_ASYNC_STORAGE_SIZE 96
#define ND_EEPROM_DEFAULT_PAGE_WRITE_MS 5u
#define ND_EEPROM_WRITE_ATTEMPTS 8u
#define ND_EEPROM_VERIFY_CHUNK 32u

typedef union {
    uint64_t align;
    uint8_t bytes[ND_EEPROM_STORAGE_SIZE];
} nd_eeprom_storage_t;

typedef union {
    uint64_t align;
    uint8_t bytes[ND_EEPROM_ASYNC_STORAGE_SIZE];
} nd_eeprom_async_storage_t;

typedef struct nd_eeprom nd_eeprom_t;
typedef struct nd_eeprom_async nd_eeprom_async_t;

#if defined(__arm__)
int nd_eeprom_bus_read(const nd_eeprom_bus_t *bus, uint8_t device,
                       uint16_t addr, uint8_t *buf, uint16_t len);
int nd_eeprom_bus_write(const nd_eeprom_bus_t *bus, uint8_t device,
                        uint16_t addr, const uint8_t *buf, uint16_t len);
void nd_eeprom_bus_delay_us(const nd_eeprom_bus_t *bus, uint32_t us);
#endif

nd_eeprom_t *nd_eeprom_init(nd_eeprom_storage_t *storage,
                            const nd_eeprom_config_t *config);
int nd_eeprom_read(nd_eeprom_t *dev, uint32_t addr, uint8_t *buf, uint16_t len);
/* Compatibility wrapper: drives the same step machine to completion. New
 * callers use the async entry points below. */
int nd_eeprom_write(nd_eeprom_t *dev, uint32_t addr, const uint8_t *buf,
                    uint16_t len);

/* One step does at most one bus read/write. start() returns NULL on invalid
 * arguments. step() returns 1 done, 0 pending, -1 failed; `now_ms` is the
 * LPTIM millisecond timebase. */
nd_eeprom_async_t *nd_eeprom_write_start(nd_eeprom_t *dev,
                                         nd_eeprom_async_storage_t *storage,
                                         uint32_t addr, const uint8_t *buf,
                                         uint16_t len, uint32_t now_ms);
int nd_eeprom_write_step(nd_eeprom_t *dev, nd_eeprom_async_t *op,
                         uint32_t now_ms);
int nd_eeprom_async_waiting(const nd_eeprom_async_t *op);
void nd_eeprom_async_abort(nd_eeprom_async_t *op);

#endif
