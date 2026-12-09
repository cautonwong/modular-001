#ifndef ND_APPLICATION_METERING_APPLICATION_H
#define ND_APPLICATION_METERING_APPLICATION_H

#include <stdint.h>

#include "domains/common/calendar.h"
#include "domains/power_control/load_control/load_control.h"
#include "domains/metering/demand.h"
#include "domains/metering/energy.h"
#include "domains/metering/metering.h"
#include "domains/power_control/tariff/tariff.h"

typedef struct {
    nd_energy_direction_t direction;
    uint32_t pulses;
    int32_t power;
    nd_datetime_t time;
    nd_load_inputs_t load;
} meter_tick_t;

typedef struct {
    uint8_t fee;
    uint8_t day_table;
    uint8_t relay_connected;
} meter_status_t;

typedef struct meter_application meter_application_t;

/* The application holds four handles and the status record. */
#if UINTPTR_MAX > 0xFFFFFFFFu
#define METER_APPLICATION_STORAGE_BYTES 40u
#else
#define METER_APPLICATION_STORAGE_BYTES 20u
#endif
typedef union {
    uint8_t bytes[METER_APPLICATION_STORAGE_BYTES];
    uintptr_t align;
} meter_application_storage_t;

static inline meter_application_t *
meter_application_of(meter_application_storage_t *storage)
{
    return (meter_application_t *)(void *)storage;
}

static inline const meter_application_t *
meter_application_of_const(const meter_application_storage_t *storage)
{
    return (const meter_application_t *)(const void *)storage;
}

meter_application_t *meter_application_init(
    meter_application_storage_t *storage, metering_state_t *metering,
    nd_demand_t *demand, load_control_state_t *load,
    const nd_tariff_table_t *tariff);

void meter_application_on_second(meter_application_t *application,
                                 const meter_tick_t *tick);

const meter_status_t *meter_application_status(
    const meter_application_t *application);

#endif
