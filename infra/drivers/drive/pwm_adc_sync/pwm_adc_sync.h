#ifndef ND_INFRA_DRIVERS_DRIVE_PWM_ADC_SYNC_H
#define ND_INFRA_DRIVERS_DRIVE_PWM_ADC_SYNC_H

#include <stdint.h>

/* 7th off-board driver: synchronized 3-phase PWM update and ADC sample read.
 * The board injects the bus; every step performs at most one bus transaction. */
#define ND_PWM_ADC_SYNC_STORAGE_BYTES 64u
#define ND_PWM_ADC_SYNC_MAX_DUTY 1000u

typedef struct {
    void *ctx;
    int (*write_pwm)(void *ctx, uint16_t duty_u, uint16_t duty_v,
                     uint16_t duty_w);
    int (*read_adc)(void *ctx, uint16_t *current_ma, uint16_t *bus_mv,
                    uint16_t *temp_c);
} nd_pwm_adc_sync_bus_t;

typedef struct {
    nd_pwm_adc_sync_bus_t bus;
} nd_pwm_adc_sync_config_t;

typedef union {
    uint64_t align;
    uint8_t bytes[ND_PWM_ADC_SYNC_STORAGE_BYTES];
} nd_pwm_adc_sync_storage_t;

typedef struct nd_pwm_adc_sync nd_pwm_adc_sync_t;

nd_pwm_adc_sync_t *nd_pwm_adc_sync_init(nd_pwm_adc_sync_storage_t *storage,
                                        const nd_pwm_adc_sync_config_t *config);
nd_pwm_adc_sync_t *nd_pwm_adc_sync_start(nd_pwm_adc_sync_t *dev,
                                         uint16_t duty_u, uint16_t duty_v,
                                         uint16_t duty_w);
/* Returns 1 done, 0 pending (one bus transaction performed), -1 failed. */
int nd_pwm_adc_sync_step(nd_pwm_adc_sync_t *dev, uint16_t *out_current_ma,
                         uint16_t *out_bus_mv, uint16_t *out_temp_c);
/* Emergency all-off: writes 0,0,0 immediately and latches a trip flag. */
int nd_pwm_adc_sync_trip_zero(nd_pwm_adc_sync_t *dev);
int nd_pwm_adc_sync_clear_trip(nd_pwm_adc_sync_t *dev);
int nd_pwm_adc_sync_tripped(const nd_pwm_adc_sync_t *dev);

#endif
