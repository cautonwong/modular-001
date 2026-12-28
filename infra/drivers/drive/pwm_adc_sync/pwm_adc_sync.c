#include "infra/drivers/drive/pwm_adc_sync/pwm_adc_sync.h"

#include <stddef.h>
#include <stdint.h>

enum {
    PWM_ADC_IDLE = 0,
    PWM_ADC_WRITE_PWM,
    PWM_ADC_READ_ADC,
    PWM_ADC_DONE,
    PWM_ADC_FAILED
};

struct nd_pwm_adc_sync {
    nd_pwm_adc_sync_config_t config;
    uint16_t duty_u;
    uint16_t duty_v;
    uint16_t duty_w;
    uint16_t current_ma;
    uint16_t bus_mv;
    uint16_t temp_c;
    uint8_t state;
    uint8_t tripped;
};

_Static_assert(sizeof(struct nd_pwm_adc_sync) <= sizeof(nd_pwm_adc_sync_storage_t),
               "pwm_adc_sync storage too small");
_Static_assert(_Alignof(struct nd_pwm_adc_sync) <= _Alignof(nd_pwm_adc_sync_storage_t),
               "pwm_adc_sync storage under-aligned");

nd_pwm_adc_sync_t *nd_pwm_adc_sync_init(nd_pwm_adc_sync_storage_t *storage,
                                        const nd_pwm_adc_sync_config_t *config)
{
    struct nd_pwm_adc_sync *dev;
    if (storage == NULL || config == NULL
        || config->bus.write_pwm == NULL || config->bus.read_adc == NULL) {
        return NULL;
    }
    dev = (struct nd_pwm_adc_sync *)(void *)storage;
    dev->config = *config;
    dev->duty_u = 0u;
    dev->duty_v = 0u;
    dev->duty_w = 0u;
    dev->current_ma = 0u;
    dev->bus_mv = 0u;
    dev->temp_c = 0u;
    dev->state = PWM_ADC_IDLE;
    dev->tripped = 0u;
    return dev;
}

nd_pwm_adc_sync_t *nd_pwm_adc_sync_start(nd_pwm_adc_sync_t *dev,
                                         uint16_t duty_u, uint16_t duty_v,
                                         uint16_t duty_w)
{
    if (dev == NULL || duty_u > ND_PWM_ADC_SYNC_MAX_DUTY
        || duty_v > ND_PWM_ADC_SYNC_MAX_DUTY
        || duty_w > ND_PWM_ADC_SYNC_MAX_DUTY || dev->tripped != 0u) {
        return NULL;
    }
    if (dev->state == PWM_ADC_WRITE_PWM || dev->state == PWM_ADC_READ_ADC) {
        return NULL;
    }
    dev->duty_u = duty_u;
    dev->duty_v = duty_v;
    dev->duty_w = duty_w;
    dev->state = PWM_ADC_WRITE_PWM;
    return dev;
}

int nd_pwm_adc_sync_step(nd_pwm_adc_sync_t *dev, uint16_t *out_current_ma,
                         uint16_t *out_bus_mv, uint16_t *out_temp_c)
{
    uint16_t current_ma;
    uint16_t bus_mv;
    uint16_t temp_c;
    if (dev == NULL) {
        return -1;
    }
    if (dev->tripped != 0u) {
        return -1;
    }
    switch (dev->state) {
    case PWM_ADC_WRITE_PWM:
        if (dev->config.bus.write_pwm(dev->config.bus.ctx, dev->duty_u,
                                      dev->duty_v, dev->duty_w) != 0) {
            dev->state = PWM_ADC_FAILED;
            return -1;
        }
        dev->state = PWM_ADC_READ_ADC;
        return 0;
    case PWM_ADC_READ_ADC:
        if (dev->config.bus.read_adc(dev->config.bus.ctx, &current_ma,
                                     &bus_mv, &temp_c) != 0) {
            dev->state = PWM_ADC_FAILED;
            return -1;
        }
        dev->current_ma = current_ma;
        dev->bus_mv = bus_mv;
        dev->temp_c = temp_c;
        dev->state = PWM_ADC_DONE;
        if (out_current_ma != NULL) {
            *out_current_ma = current_ma;
        }
        if (out_bus_mv != NULL) {
            *out_bus_mv = bus_mv;
        }
        if (out_temp_c != NULL) {
            *out_temp_c = temp_c;
        }
        return 1;
    case PWM_ADC_DONE:
        if (out_current_ma != NULL) {
            *out_current_ma = dev->current_ma;
        }
        if (out_bus_mv != NULL) {
            *out_bus_mv = dev->bus_mv;
        }
        if (out_temp_c != NULL) {
            *out_temp_c = dev->temp_c;
        }
        return 1;
    case PWM_ADC_FAILED:
        return -1;
    case PWM_ADC_IDLE:
    default:
        return 0;
    }
}

int nd_pwm_adc_sync_trip_zero(nd_pwm_adc_sync_t *dev)
{
    int result;
    if (dev == NULL) {
        return -1;
    }
    dev->duty_u = 0u;
    dev->duty_v = 0u;
    dev->duty_w = 0u;
    dev->tripped = 1u;
    dev->state = PWM_ADC_IDLE;
    result = dev->config.bus.write_pwm(dev->config.bus.ctx, 0u, 0u, 0u);
    return result == 0 ? 0 : -1;
}

int nd_pwm_adc_sync_clear_trip(nd_pwm_adc_sync_t *dev)
{
    if (dev == NULL) {
        return -1;
    }
    dev->tripped = 0u;
    dev->state = PWM_ADC_IDLE;
    return 0;
}

int nd_pwm_adc_sync_tripped(const nd_pwm_adc_sync_t *dev)
{
    return dev != NULL && dev->tripped != 0u ? 1 : 0;
}
