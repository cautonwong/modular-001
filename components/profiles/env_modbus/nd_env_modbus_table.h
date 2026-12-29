#ifndef ND_PROFILES_ENV_MODBUS_TABLE_H
#define ND_PROFILES_ENV_MODBUS_TABLE_H

#include <stdint.h>

#include "domains/sensor/env_monitor.h"

/*
 * Compact 10-byte static const Modbus register row for the environment
 * monitor profile; no callbacks and no indirect calls. Register values are
 * fixed-point integers: temperature is 0.1 degC biased by +4000 (so -40.0 to
 * +40.0 degC), humidity is 0.1 %RH, pressure is 0.1 hPa. Threshold rows carry
 * the same encoding as their metric row; hysteresis and debounce rows carry
 * their raw domain integer.
 */
typedef struct {
    uint16_t reg_addr;
    uint8_t kind;
    uint8_t access;
    uint16_t min_val;
    uint16_t max_val;
    uint16_t scale;
} nd_env_reg_entry_t;

_Static_assert(sizeof(nd_env_reg_entry_t) <= 10u,
               "env modbus table entry must stay <= 10 bytes");

#define ND_ENV_MODBUS_ACCESS_R 1u
#define ND_ENV_MODBUS_ACCESS_W 2u
#define ND_ENV_MODBUS_ACCESS_RW (ND_ENV_MODBUS_ACCESS_R | ND_ENV_MODBUS_ACCESS_W)
#define ND_ENV_MODBUS_CLEAR_REG 0x001Fu
#define ND_ENV_MODBUS_TEMP_BIAS 4000

enum {
    ND_ENV_KIND_TEMP = 0u,
    ND_ENV_KIND_HUMIDITY,
    ND_ENV_KIND_PRESSURE,
    ND_ENV_KIND_ALARM,
    ND_ENV_KIND_LATCHED,
    ND_ENV_KIND_TEMP_HIGH,
    ND_ENV_KIND_TEMP_LOW,
    ND_ENV_KIND_HUM_HIGH,
    ND_ENV_KIND_HUM_LOW,
    ND_ENV_KIND_PRESS_HIGH,
    ND_ENV_KIND_PRESS_LOW,
    ND_ENV_KIND_HYSTERESIS,
    ND_ENV_KIND_DEBOUNCE,
    ND_ENV_KIND_CLEAR
};

int nd_env_modbus_read(const nd_env_monitor_t *mon, uint16_t reg_addr,
                       uint16_t *value);
int nd_env_modbus_write(nd_env_monitor_t *mon, uint16_t reg_addr,
                        uint16_t value);
uint16_t nd_env_modbus_table_count(void);

#endif
