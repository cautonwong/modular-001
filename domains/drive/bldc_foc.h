#ifndef ND_DOMAIN_DRIVE_BLDC_FOC_H
#define ND_DOMAIN_DRIVE_BLDC_FOC_H

#include <stdint.h>

/* Q15 fixed-point BLDC pump/fan FOC domain with latching hard protections. */
#define ND_BLDC_FOC_STORAGE_BYTES 128u
#define ND_BLDC_FAULT_OVERCURRENT (1u << 0)
#define ND_BLDC_FAULT_OVERTEMP (1u << 1)
#define ND_BLDC_FAULT_STALL (1u << 2)

typedef struct {
    int32_t limit_ma;
    int16_t limit_c;
    uint16_t stall_limit;
} nd_bldc_foc_config_t;

typedef struct {
    int32_t i_peak_ma;
    int32_t v_bus_mv;
    int16_t temp_c;
    uint16_t angle_q15;
    uint16_t speed_rpm;
    uint16_t stall_ticks;
} nd_bldc_foc_input_t;

typedef struct {
    uint16_t duty_u;
    uint16_t duty_v;
    uint16_t duty_w;
    uint32_t fault_mask;
} nd_bldc_foc_output_t;

typedef struct {
    int32_t current_ma;
    int32_t bus_mv;
    int16_t temp_c;
    uint16_t speed_rpm;
    uint16_t target_duty;
    uint16_t duty_u;
    uint16_t duty_v;
    uint16_t duty_w;
    uint32_t fault_mask;
    uint8_t enabled;
} nd_bldc_foc_status_t;

typedef union {
    uint64_t align;
    uint8_t bytes[ND_BLDC_FOC_STORAGE_BYTES];
} nd_bldc_foc_storage_t;

typedef struct nd_bldc_foc nd_bldc_foc_t;

nd_bldc_foc_t *nd_bldc_foc_init(nd_bldc_foc_storage_t *storage,
                                const nd_bldc_foc_config_t *config);
int nd_bldc_foc_set_target_duty(nd_bldc_foc_t *foc, uint16_t target_duty);
int nd_bldc_foc_set_enable(nd_bldc_foc_t *foc, uint8_t enable);
int nd_bldc_foc_get_control(const nd_bldc_foc_t *foc, uint16_t *target_duty,
                            uint8_t *enabled);
int nd_bldc_foc_step(nd_bldc_foc_t *foc, const nd_bldc_foc_input_t *input,
                     nd_bldc_foc_output_t *output);
int nd_bldc_foc_clear_fault(nd_bldc_foc_t *foc,
                            const nd_bldc_foc_input_t *current_input);
uint32_t nd_bldc_foc_fault_mask(const nd_bldc_foc_t *foc);
int nd_bldc_foc_status(const nd_bldc_foc_t *foc,
                       nd_bldc_foc_status_t *status);

#endif
