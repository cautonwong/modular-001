#include "components/profiles/env_modbus/nd_env_modbus_table.h"

#include <stddef.h>

static const nd_env_reg_entry_t nd_env_regs[] = {
    {0x0000u, ND_ENV_KIND_TEMP, ND_ENV_MODBUS_ACCESS_R, 0u, 8000u, 100u},
    {0x0001u, ND_ENV_KIND_HUMIDITY, ND_ENV_MODBUS_ACCESS_R, 0u, 10000u, 100u},
    {0x0002u, ND_ENV_KIND_PRESSURE, ND_ENV_MODBUS_ACCESS_R, 0u, 12000u, 10000u},
    {0x0003u, ND_ENV_KIND_ALARM, ND_ENV_MODBUS_ACCESS_R, 0u, 0x7Fu, 1u},
    {0x0004u, ND_ENV_KIND_LATCHED, ND_ENV_MODBUS_ACCESS_R, 0u, 0x7Fu, 1u},
    {0x0010u, ND_ENV_KIND_TEMP_HIGH, ND_ENV_MODBUS_ACCESS_RW, 0u, 8000u, 100u},
    {0x0011u, ND_ENV_KIND_TEMP_LOW, ND_ENV_MODBUS_ACCESS_RW, 0u, 8000u, 100u},
    {0x0012u, ND_ENV_KIND_HUM_HIGH, ND_ENV_MODBUS_ACCESS_RW, 0u, 10000u, 100u},
    {0x0013u, ND_ENV_KIND_HUM_LOW, ND_ENV_MODBUS_ACCESS_RW, 0u, 10000u, 100u},
    {0x0014u, ND_ENV_KIND_PRESS_HIGH, ND_ENV_MODBUS_ACCESS_RW, 0u, 12000u, 10000u},
    {0x0015u, ND_ENV_KIND_PRESS_LOW, ND_ENV_MODBUS_ACCESS_RW, 0u, 12000u, 10000u},
    {0x0016u, ND_ENV_KIND_HYSTERESIS, ND_ENV_MODBUS_ACCESS_RW, 0u, 10000u, 1u},
    {0x0017u, ND_ENV_KIND_DEBOUNCE, ND_ENV_MODBUS_ACCESS_RW, 1u, 16u, 1u},
    {ND_ENV_MODBUS_CLEAR_REG, ND_ENV_KIND_CLEAR, ND_ENV_MODBUS_ACCESS_W, 1u, 1u, 1u},
};

static const nd_env_reg_entry_t *find_reg(uint16_t reg_addr)
{
    for (size_t index = 0u;
         index < sizeof(nd_env_regs) / sizeof(nd_env_regs[0]); index++) {
        if (nd_env_regs[index].reg_addr == reg_addr) {
            return &nd_env_regs[index];
        }
    }
    return NULL;
}

static uint16_t clamp_u16(int32_t value)
{
    if (value < 0) {
        return 0u;
    }
    if (value > 65535) {
        return 65535u;
    }
    return (uint16_t)value;
}

/* Fixed-point register scaling shared by the metric and threshold rows. */
static uint16_t scale_milli(uint8_t kind, int32_t milli)
{
    int32_t divisor = (kind == ND_ENV_KIND_PRESSURE
                       || kind == ND_ENV_KIND_PRESS_HIGH
                       || kind == ND_ENV_KIND_PRESS_LOW) ? 10000
                      : (kind == ND_ENV_KIND_HYSTERESIS
                         || kind == ND_ENV_KIND_DEBOUNCE) ? 1 : 100;
    int32_t raw = milli / divisor;
    if (kind == ND_ENV_KIND_TEMP || kind == ND_ENV_KIND_TEMP_HIGH
        || kind == ND_ENV_KIND_TEMP_LOW) {
        raw += ND_ENV_MODBUS_TEMP_BIAS;
    }
    return clamp_u16(raw);
}

static int32_t unscale_milli(uint8_t kind, uint16_t raw)
{
    int32_t value = (int32_t)raw;
    int32_t factor = (kind == ND_ENV_KIND_PRESS_HIGH
                      || kind == ND_ENV_KIND_PRESS_LOW) ? 10000
                     : (kind == ND_ENV_KIND_HYSTERESIS
                        || kind == ND_ENV_KIND_DEBOUNCE) ? 1 : 100;
    if (kind == ND_ENV_KIND_TEMP_HIGH || kind == ND_ENV_KIND_TEMP_LOW) {
        value -= ND_ENV_MODBUS_TEMP_BIAS;
    }
    return value * factor;
}

static uint8_t threshold_metric(uint8_t kind)
{
    if (kind == ND_ENV_KIND_TEMP_HIGH || kind == ND_ENV_KIND_TEMP_LOW) {
        return ND_ENV_METRIC_TEMP;
    }
    if (kind == ND_ENV_KIND_HUM_HIGH || kind == ND_ENV_KIND_HUM_LOW) {
        return ND_ENV_METRIC_HUMIDITY;
    }
    return ND_ENV_METRIC_PRESSURE;
}

static uint8_t threshold_high(uint8_t kind)
{
    return (uint8_t)(kind == ND_ENV_KIND_TEMP_HIGH
                     || kind == ND_ENV_KIND_HUM_HIGH
                     || kind == ND_ENV_KIND_PRESS_HIGH);
}

static int is_threshold(uint8_t kind)
{
    return kind >= ND_ENV_KIND_TEMP_HIGH && kind <= ND_ENV_KIND_PRESS_LOW;
}

int nd_env_modbus_read(const nd_env_monitor_t *mon, uint16_t reg_addr,
                       uint16_t *value)
{
    const nd_env_reg_entry_t *entry = find_reg(reg_addr);
    nd_env_monitor_status_t status;
    int32_t milli = 0;
    uint32_t raw = 0;

    if (mon == NULL || value == NULL || entry == NULL
        || (entry->access & ND_ENV_MODBUS_ACCESS_R) == 0u
        || nd_env_monitor_status(mon, &status) != 0) {
        return -1;
    }
    switch (entry->kind) {
    case ND_ENV_KIND_TEMP: raw = (uint32_t)scale_milli(entry->kind,
                                                       status.temp_mc); break;
    case ND_ENV_KIND_HUMIDITY: raw = (uint32_t)scale_milli(entry->kind,
                                                           status.humidity_mp); break;
    case ND_ENV_KIND_PRESSURE: raw = (uint32_t)scale_milli(entry->kind,
                                                           status.pressure_mpa); break;
    case ND_ENV_KIND_ALARM: raw = status.alarm_mask; break;
    case ND_ENV_KIND_LATCHED: raw = status.latched_mask; break;
    case ND_ENV_KIND_HYSTERESIS:
        if (nd_env_monitor_get_hysteresis(mon, &milli) != 0) return -1;
        raw = (uint32_t)clamp_u16(milli);
        break;
    case ND_ENV_KIND_DEBOUNCE:
        if (nd_env_monitor_get_debounce(mon, &raw) != 0) return -1;
        break;
    case ND_ENV_KIND_CLEAR:
        return -1;
    default:
        if (!is_threshold(entry->kind)
            || nd_env_monitor_get_threshold(
                   mon, threshold_metric(entry->kind),
                   threshold_high(entry->kind), &milli) != 0) {
            return -1;
        }
        raw = (uint32_t)scale_milli(entry->kind, milli);
        break;
    }
    *value = (uint16_t)raw;
    return 0;
}

int nd_env_modbus_write(nd_env_monitor_t *mon, uint16_t reg_addr,
                        uint16_t value)
{
    const nd_env_reg_entry_t *entry = find_reg(reg_addr);

    if (mon == NULL || entry == NULL
        || (entry->access & ND_ENV_MODBUS_ACCESS_W) == 0u
        || value < entry->min_val || value > entry->max_val) {
        return -1;
    }
    switch (entry->kind) {
    case ND_ENV_KIND_HYSTERESIS:
        return nd_env_monitor_set_hysteresis(mon, (int32_t)value);
    case ND_ENV_KIND_DEBOUNCE:
        return nd_env_monitor_set_debounce(mon, (uint32_t)value);
    case ND_ENV_KIND_CLEAR:
        return nd_env_monitor_clear_alarms(mon, NULL) == 1 ? 0 : -1;
    default:
        if (!is_threshold(entry->kind)) {
            return -1;
        }
        return nd_env_monitor_set_threshold(
            mon, threshold_metric(entry->kind),
            threshold_high(entry->kind),
            unscale_milli(entry->kind, value));
    }
}

uint16_t nd_env_modbus_table_count(void)
{
    return (uint16_t)(sizeof(nd_env_regs) / sizeof(nd_env_regs[0]));
}
