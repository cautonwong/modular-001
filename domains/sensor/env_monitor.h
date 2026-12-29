#ifndef ND_DOMAIN_SENSOR_ENV_MONITOR_H
#define ND_DOMAIN_SENSOR_ENV_MONITOR_H

#include <stdint.h>

/*
 * Fixed-point environmental monitor domain (C87 third product line).
 *
 * Temperature is millidegree Celsius, relative humidity is milli-percent and
 * pressure is millipascal, all integer Q-math with no float, no heap and no
 * mutable global state. Six threshold alarms (high/low per metric) are
 * debounced and latched: an alarm bit stays latched until the caller clears
 * it while the condition is inside the hysteresis band again.
 */
#define ND_ENV_MONITOR_STORAGE_BYTES 128u

#define ND_ENV_METRIC_TEMP 0u
#define ND_ENV_METRIC_HUMIDITY 1u
#define ND_ENV_METRIC_PRESSURE 2u

#define ND_ENV_ALARM_TEMP_HIGH (1u << 0)
#define ND_ENV_ALARM_TEMP_LOW (1u << 1)
#define ND_ENV_ALARM_HUM_HIGH (1u << 2)
#define ND_ENV_ALARM_HUM_LOW (1u << 3)
#define ND_ENV_ALARM_PRESS_HIGH (1u << 4)
#define ND_ENV_ALARM_PRESS_LOW (1u << 5)
#define ND_ENV_ALARM_SENSOR (1u << 6)
#define ND_ENV_ALARM_ALL (0x7Fu)

typedef struct {
    int32_t temp_high_mc;
    int32_t temp_low_mc;
    int32_t humidity_high_mp;
    int32_t humidity_low_mp;
    int32_t pressure_high_mpa;
    int32_t pressure_low_mpa;
    int32_t hysteresis_milli;
    uint32_t debounce_samples;
} nd_env_monitor_config_t;

typedef struct {
    int32_t temp_mc;
    int32_t humidity_mp;
    int32_t pressure_mpa;
    uint8_t sample_valid;
} nd_env_monitor_input_t;

typedef struct {
    int32_t temp_mc;
    int32_t humidity_mp;
    int32_t pressure_mpa;
    uint32_t alarm_mask;
    uint32_t latched_mask;
    uint32_t samples;
} nd_env_monitor_status_t;

typedef union {
    uint64_t align;
    uint8_t bytes[ND_ENV_MONITOR_STORAGE_BYTES];
} nd_env_monitor_storage_t;

typedef struct nd_env_monitor nd_env_monitor_t;

nd_env_monitor_t *nd_env_monitor_init(nd_env_monitor_storage_t *storage,
                                      const nd_env_monitor_config_t *config);
int nd_env_monitor_step(nd_env_monitor_t *mon,
                        const nd_env_monitor_input_t *input,
                        nd_env_monitor_status_t *status);
int nd_env_monitor_status(const nd_env_monitor_t *mon,
                          nd_env_monitor_status_t *status);
uint32_t nd_env_monitor_alarm_mask(const nd_env_monitor_t *mon);
uint32_t nd_env_monitor_latched_mask(const nd_env_monitor_t *mon);
int nd_env_monitor_clear_alarms(nd_env_monitor_t *mon,
                                const nd_env_monitor_input_t *input);
int nd_env_monitor_get_threshold(const nd_env_monitor_t *mon, uint8_t metric,
                                 uint8_t high, int32_t *value);
int nd_env_monitor_set_threshold(nd_env_monitor_t *mon, uint8_t metric,
                                 uint8_t high, int32_t value);
int nd_env_monitor_get_hysteresis(const nd_env_monitor_t *mon, int32_t *milli);
int nd_env_monitor_set_hysteresis(nd_env_monitor_t *mon, int32_t milli);
int nd_env_monitor_get_debounce(const nd_env_monitor_t *mon, uint32_t *samples);
int nd_env_monitor_set_debounce(nd_env_monitor_t *mon, uint32_t samples);

#endif
