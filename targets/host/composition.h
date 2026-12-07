#ifndef ND_TARGET_HOST_COMPOSITION_H
#define ND_TARGET_HOST_COMPOSITION_H

#include <stdint.h>

#include "components/services/metering/application.h"
#include "domains/common/parameter_store.h"
#include "domains/common/store.h"
#include "domains/power_control/load_control/load_control.h"
#include "domains/metering/demand.h"
#include "domains/metering/energy.h"
#include "domains/metering/metering.h"

typedef struct {
    nd_store_t *energy_store;
    uint32_t energy_block_offset;
    nd_parameter_store_t *parameters;
    metering_config_t metering;
    nd_demand_config_t demand;
} host_config_t;

typedef meter_tick_t host_tick_t;

typedef struct {
    uint8_t fee;
    uint8_t day_table;
    uint8_t relay_connected;
    uint32_t demand;
    int64_t energy_0_01_kwh;
} host_status_t;

typedef struct host_composition host_composition_t;

#define HOST_COMPOSITION_STORAGE_BYTES 1040u
typedef union {
    uint8_t bytes[HOST_COMPOSITION_STORAGE_BYTES];
    uint64_t align;
} host_composition_storage_t;

static inline host_composition_t *
host_composition_of(host_composition_storage_t *storage)
{
    return (host_composition_t *)(void *)storage;
}

static inline const host_composition_t *
host_composition_of_const(const host_composition_storage_t *storage)
{
    return (const host_composition_t *)(const void *)storage;
}

host_composition_t *host_composition_init(host_composition_storage_t *storage,
                                          const host_config_t *config);

int host_composition_boot(host_composition_t *composition);

void host_composition_set_load_command(host_composition_t *composition,
                                       uint8_t command);

void host_composition_second(host_composition_t *composition,
                             const host_tick_t *tick);

int host_composition_save(host_composition_t *composition);

void host_composition_status(const host_composition_t *composition,
                             host_status_t *status);

#endif
