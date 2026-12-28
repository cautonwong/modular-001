#ifndef ND_INFRA_DRIVERS_METERING_ADS1115_H
#define ND_INFRA_DRIVERS_METERING_ADS1115_H

#include <stdint.h>

#define ND_ADS1115_STORAGE_BYTES 64u

typedef struct {
    void *ctx;
    int (*write_reg16)(void *ctx, uint8_t addr, uint8_t reg, uint16_t value);
    int (*read_reg16)(void *ctx, uint8_t addr, uint8_t reg, uint16_t *value);
} nd_ads1115_bus_t;

typedef union {
    uint64_t align;
    uint8_t bytes[ND_ADS1115_STORAGE_BYTES];
} nd_ads1115_storage_t;

typedef struct nd_ads1115 nd_ads1115_t;

nd_ads1115_t *nd_ads1115_init(nd_ads1115_storage_t *storage,
                              const nd_ads1115_bus_t *bus);
nd_ads1115_t *nd_ads1115_start(nd_ads1115_t *dev, uint8_t addr,
                               uint8_t channel, uint8_t pga,
                               uint8_t max_polls);
int nd_ads1115_step(nd_ads1115_t *dev, int16_t *out_result);
uint8_t nd_ads1115_polls(const nd_ads1115_t *dev);

#endif
