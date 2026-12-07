#ifndef ND_APPLICATION_METERING_DEMAND_REGISTRY_H
#define ND_APPLICATION_METERING_DEMAND_REGISTRY_H

#include <stdint.h>

#include "domains/metering/demand.h"

typedef struct {
    const int32_t *power;
    uint32_t output_oad;
    nd_demand_config_t config;
} nd_demand_entry_config_t;

typedef void (*nd_demand_update_cb_t)(void *ctx, uint32_t output_oad,
                                      nd_demand_update_t update,
                                      uint32_t value, uint32_t fee_value);

typedef struct nd_demand_registry nd_demand_registry_t;

typedef struct {
    const nd_demand_entry_config_t *entries; /* count entries */
    nd_demand_storage_t *demand_storage;     /* count entries */
    uint8_t count;
} nd_demand_registry_config_t;

#if UINTPTR_MAX > 0xFFFFFFFFu
#define ND_DEMAND_REGISTRY_STORAGE_BYTES 24u
#else
#define ND_DEMAND_REGISTRY_STORAGE_BYTES 12u
#endif
typedef union {
    uint8_t bytes[ND_DEMAND_REGISTRY_STORAGE_BYTES];
    uintptr_t align;
} nd_demand_registry_storage_t;

static inline nd_demand_registry_t *
nd_demand_registry_of(nd_demand_registry_storage_t *storage)
{
    return (nd_demand_registry_t *)(void *)storage;
}

static inline const nd_demand_registry_t *
nd_demand_registry_of_const(const nd_demand_registry_storage_t *storage)
{
    return (const nd_demand_registry_t *)(const void *)storage;
}

nd_demand_registry_t *nd_demand_registry_init(
    nd_demand_registry_storage_t *storage,
    const nd_demand_registry_config_t *config);

void nd_demand_registry_on_second(nd_demand_registry_t *registry);

void nd_demand_registry_on_minute(nd_demand_registry_t *registry,
                                  nd_demand_update_cb_t callback, void *ctx);

void nd_demand_registry_reset(nd_demand_registry_t *registry);

#endif
