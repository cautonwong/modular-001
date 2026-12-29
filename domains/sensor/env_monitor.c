#include "domains/sensor/env_monitor.h"

#include <stddef.h>
#include <string.h>

#define ENV_ALARM_BITS 6u

struct nd_env_monitor {
    nd_env_monitor_config_t config;
    int32_t temp_mc;
    int32_t humidity_mp;
    int32_t pressure_mpa;
    uint32_t alarm_mask;
    uint32_t latched_mask;
    uint8_t assert_count[ENV_ALARM_BITS + 1u];
    uint8_t release_count[ENV_ALARM_BITS];
    uint8_t sample_valid;
    uint32_t samples;
};

_Static_assert(sizeof(struct nd_env_monitor) <=
                   sizeof(nd_env_monitor_storage_t),
               "env monitor storage too small");
_Static_assert(_Alignof(struct nd_env_monitor) <=
                   _Alignof(nd_env_monitor_storage_t),
               "env monitor storage under-aligned");
_Static_assert(ND_ENV_MONITOR_STORAGE_BYTES >= 64u,
               "env monitor storage must carry the full FSM state");

static int env_config_ok(const nd_env_monitor_config_t *config)
{
    if (config == NULL || config->debounce_samples == 0u
        || config->debounce_samples > 16u || config->hysteresis_milli < 0) {
        return 0;
    }
    if (config->temp_low_mc >= config->temp_high_mc
        || config->humidity_low_mp >= config->humidity_high_mp
        || config->pressure_low_mpa >= config->pressure_high_mpa) {
        return 0;
    }
    return 1;
}

nd_env_monitor_t *nd_env_monitor_init(nd_env_monitor_storage_t *storage,
                                      const nd_env_monitor_config_t *config)
{
    struct nd_env_monitor *mon;

    if (storage == NULL || !env_config_ok(config)) {
        return NULL;
    }
    memset(storage, 0, sizeof(*storage));
    mon = (struct nd_env_monitor *)(void *)storage;
    mon->config = *config;
    return mon;
}

static int32_t env_threshold(const nd_env_monitor_config_t *config,
                             uint8_t bit)
{
    switch (bit) {
    case 0: return config->temp_high_mc;
    case 1: return config->temp_low_mc;
    case 2: return config->humidity_high_mp;
    case 3: return config->humidity_low_mp;
    case 4: return config->pressure_high_mpa;
    default: return config->pressure_low_mpa;
    }
}

static void env_alarm_step(uint8_t bit, int32_t value, int32_t limit,
                           int32_t hysteresis, uint8_t high,
                           uint32_t debounce, uint32_t *active,
                           uint32_t *latched, uint8_t *assert_count,
                           uint8_t *release_count)
{
    uint32_t mask = 1u << bit;
    int32_t span = high != 0u ? (int32_t)(hysteresis) : -(int32_t)hysteresis;
    int32_t release_limit = limit - span; /* high: limit-hyst, low: limit+hyst */
    int asserted = high != 0u ? (value >= limit) : (value <= limit);
    int released = high != 0u ? (value < release_limit)
                              : (value > release_limit);

    if ((*active & mask) == 0u) {
        if (asserted) {
            if (assert_count[bit] < 255u) {
                assert_count[bit]++;
            }
            if (assert_count[bit] >= debounce) {
                *active |= mask;
                *latched |= mask;
                assert_count[bit] = 0u;
                release_count[bit] = 0u;
            }
        } else {
            assert_count[bit] = 0u;
        }
        return;
    }
    if (released) {
        if (release_count[bit] < 255u) {
            release_count[bit]++;
        }
        if (release_count[bit] >= debounce) {
            *active &= ~mask;
            release_count[bit] = 0u;
        }
    } else {
        release_count[bit] = 0u;
    }
}

int nd_env_monitor_step(nd_env_monitor_t *mon,
                        const nd_env_monitor_input_t *input,
                        nd_env_monitor_status_t *status)
{
    struct nd_env_monitor *state = (struct nd_env_monitor *)mon;
    const nd_env_monitor_config_t *config;
    uint8_t bit;

    if (state == NULL || input == NULL) {
        return -1;
    }
    config = &state->config;
    if (input->sample_valid == 0u) {
        state->sample_valid = 0u;
        if (state->assert_count[ENV_ALARM_BITS] < 255u) {
            state->assert_count[ENV_ALARM_BITS]++;
        }
        if (state->assert_count[ENV_ALARM_BITS] >= config->debounce_samples) {
            state->alarm_mask |= ND_ENV_ALARM_SENSOR;
            state->latched_mask |= ND_ENV_ALARM_SENSOR;
        }
    } else {
        state->sample_valid = 1u;
        state->assert_count[ENV_ALARM_BITS] = 0u;
        state->alarm_mask &= ~ND_ENV_ALARM_SENSOR;
        state->temp_mc = input->temp_mc;
        state->humidity_mp = input->humidity_mp;
        state->pressure_mpa = input->pressure_mpa;
        for (bit = 0u; bit < ENV_ALARM_BITS; bit++) {
            uint8_t high = (uint8_t)((bit & 1u) == 0u);
            int32_t limit = env_threshold(config, bit);
            int32_t value = bit < 2u ? state->temp_mc
                : (bit < 4u ? state->humidity_mp : state->pressure_mpa);
            env_alarm_step(bit, value, limit, config->hysteresis_milli, high,
                           config->debounce_samples, &state->alarm_mask,
                           &state->latched_mask, state->assert_count,
                           state->release_count);
        }
        if (state->samples < UINT32_MAX) {
            state->samples++;
        }
    }
    if (status != NULL) {
        status->temp_mc = state->temp_mc;
        status->humidity_mp = state->humidity_mp;
        status->pressure_mpa = state->pressure_mpa;
        status->alarm_mask = state->alarm_mask;
        status->latched_mask = state->latched_mask;
        status->samples = state->samples;
    }
    return 0;
}

int nd_env_monitor_status(const nd_env_monitor_t *mon,
                          nd_env_monitor_status_t *status)
{
    const struct nd_env_monitor *state = (const struct nd_env_monitor *)mon;

    if (state == NULL || status == NULL) {
        return -1;
    }
    status->temp_mc = state->temp_mc;
    status->humidity_mp = state->humidity_mp;
    status->pressure_mpa = state->pressure_mpa;
    status->alarm_mask = state->alarm_mask;
    status->latched_mask = state->latched_mask;
    status->samples = state->samples;
    return 0;
}

uint32_t nd_env_monitor_alarm_mask(const nd_env_monitor_t *mon)
{
    const struct nd_env_monitor *state = (const struct nd_env_monitor *)mon;
    return state == NULL ? 0u : state->alarm_mask;
}

uint32_t nd_env_monitor_latched_mask(const nd_env_monitor_t *mon)
{
    const struct nd_env_monitor *state = (const struct nd_env_monitor *)mon;
    return state == NULL ? 0u : state->latched_mask;
}

int nd_env_monitor_clear_alarms(nd_env_monitor_t *mon,
                                const nd_env_monitor_input_t *input)
{
    struct nd_env_monitor *state = (struct nd_env_monitor *)mon;
    uint32_t clearable;

    if (state == NULL) {
        return -1;
    }
    if (input != NULL && nd_env_monitor_step(state, input, NULL) != 0) {
        return -1;
    }
    /* Safe clear: a latched bit is released only when its active condition
     * is already gone, so an alarm that is still true cannot be dismissed. */
    clearable = state->latched_mask & ~state->alarm_mask;
    state->latched_mask &= ~clearable;
    return clearable != 0u ? 1 : 0;
}

int nd_env_monitor_get_threshold(const nd_env_monitor_t *mon, uint8_t metric,
                                 uint8_t high, int32_t *value)
{
    const struct nd_env_monitor *state = (const struct nd_env_monitor *)mon;

    if (state == NULL || value == NULL || metric > ND_ENV_METRIC_PRESSURE) {
        return -1;
    }
    *value = env_threshold(&state->config,
                           (uint8_t)(metric * 2u + (high != 0u ? 0u : 1u)));
    return 0;
}

int nd_env_monitor_set_threshold(nd_env_monitor_t *mon, uint8_t metric,
                                 uint8_t high, int32_t value)
{
    struct nd_env_monitor *state = (struct nd_env_monitor *)mon;
    int32_t low;
    int32_t high_value;

    if (state == NULL || metric > ND_ENV_METRIC_PRESSURE) {
        return -1;
    }
    low = env_threshold(&state->config, (uint8_t)(metric * 2u + 1u));
    high_value = env_threshold(&state->config, (uint8_t)(metric * 2u));
    if (high != 0u) {
        if (value <= low) {
            return -1;
        }
        high_value = value;
    } else {
        if (value >= high_value) {
            return -1;
        }
        low = value;
    }
    if (metric == ND_ENV_METRIC_TEMP) {
        state->config.temp_low_mc = low;
        state->config.temp_high_mc = high_value;
    } else if (metric == ND_ENV_METRIC_HUMIDITY) {
        state->config.humidity_low_mp = low;
        state->config.humidity_high_mp = high_value;
    } else {
        state->config.pressure_low_mpa = low;
        state->config.pressure_high_mpa = high_value;
    }
    return 0;
}

int nd_env_monitor_get_hysteresis(const nd_env_monitor_t *mon, int32_t *milli)
{
    const struct nd_env_monitor *state = (const struct nd_env_monitor *)mon;

    if (state == NULL || milli == NULL) {
        return -1;
    }
    *milli = state->config.hysteresis_milli;
    return 0;
}

int nd_env_monitor_set_hysteresis(nd_env_monitor_t *mon, int32_t milli)
{
    struct nd_env_monitor *state = (struct nd_env_monitor *)mon;

    if (state == NULL || milli < 0) {
        return -1;
    }
    state->config.hysteresis_milli = milli;
    return 0;
}

int nd_env_monitor_get_debounce(const nd_env_monitor_t *mon, uint32_t *samples)
{
    const struct nd_env_monitor *state = (const struct nd_env_monitor *)mon;

    if (state == NULL || samples == NULL) {
        return -1;
    }
    *samples = state->config.debounce_samples;
    return 0;
}

int nd_env_monitor_set_debounce(nd_env_monitor_t *mon, uint32_t samples)
{
    struct nd_env_monitor *state = (struct nd_env_monitor *)mon;

    if (state == NULL || samples == 0u || samples > 16u) {
        return -1;
    }
    state->config.debounce_samples = samples;
    return 0;
}
