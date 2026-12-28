#include "domains/drive/bldc_foc.h"

#include <stddef.h>
#include <stdint.h>

struct nd_bldc_foc {
    nd_bldc_foc_config_t config;
    nd_bldc_foc_input_t last_input;
    uint32_t fault_mask;
    uint16_t target_duty;
    uint16_t duty_u;
    uint16_t duty_v;
    uint16_t duty_w;
    uint8_t enabled;
};

_Static_assert(sizeof(struct nd_bldc_foc) <= sizeof(nd_bldc_foc_storage_t),
               "bldc foc storage too small");
_Static_assert(_Alignof(struct nd_bldc_foc) <= _Alignof(nd_bldc_foc_storage_t),
               "bldc foc storage under-aligned");

static uint32_t sample_faults(const nd_bldc_foc_config_t *config,
                              const nd_bldc_foc_input_t *input)
{
    uint32_t faults = 0u;
    if (input->i_peak_ma > config->limit_ma
        || input->i_peak_ma < -config->limit_ma) {
        faults |= ND_BLDC_FAULT_OVERCURRENT;
    }
    if (input->temp_c > config->limit_c) {
        faults |= ND_BLDC_FAULT_OVERTEMP;
    }
    if (input->stall_ticks >= config->stall_limit) {
        faults |= ND_BLDC_FAULT_STALL;
    }
    return faults;
}

static int32_t q15_triangle(uint16_t phase)
{
    uint32_t p = (uint32_t)(phase & 0x7FFFu);
    if (p < 0x4000u) {
        return (int32_t)((uint32_t)p * 2u) - 0x8000;
    }
    return 0x8000 - (int32_t)((p - 0x4000u) * 2u);
}

static uint16_t phase_duty(uint16_t angle, uint16_t offset,
                           uint16_t amplitude)
{
    int32_t tri = q15_triangle((uint16_t)(angle + offset));
    uint32_t biased = (uint32_t)(32768 + tri);
    uint32_t duty = ((uint32_t)amplitude * biased) >> 16;
    if (duty > 1000u) {
        duty = 1000u;
    }
    return (uint16_t)duty;
}

nd_bldc_foc_t *nd_bldc_foc_init(nd_bldc_foc_storage_t *storage,
                                const nd_bldc_foc_config_t *config)
{
    struct nd_bldc_foc *foc;
    if (storage == NULL || config == NULL || config->limit_ma <= 0
        || config->stall_limit == 0u) {
        return NULL;
    }
    foc = (struct nd_bldc_foc *)(void *)storage;
    foc->config = *config;
    foc->last_input.i_peak_ma = 0;
    foc->last_input.v_bus_mv = 0;
    foc->last_input.temp_c = 0;
    foc->last_input.angle_q15 = 0u;
    foc->last_input.speed_rpm = 0u;
    foc->last_input.stall_ticks = 0u;
    foc->fault_mask = 0u;
    foc->target_duty = 0u;
    foc->duty_u = 0u;
    foc->duty_v = 0u;
    foc->duty_w = 0u;
    foc->enabled = 0u;
    return foc;
}

int nd_bldc_foc_set_target_duty(nd_bldc_foc_t *foc, uint16_t target_duty)
{
    if (foc == NULL || target_duty > 1000u) {
        return -1;
    }
    foc->target_duty = target_duty;
    return 0;
}

int nd_bldc_foc_set_enable(nd_bldc_foc_t *foc, uint8_t enable)
{
    if (foc == NULL) {
        return -1;
    }
    foc->enabled = enable != 0u ? 1u : 0u;
    return 0;
}

int nd_bldc_foc_get_control(const nd_bldc_foc_t *foc, uint16_t *target_duty,
                            uint8_t *enabled)
{
    if (foc == NULL) {
        return -1;
    }
    if (target_duty != NULL) {
        *target_duty = foc->target_duty;
    }
    if (enabled != NULL) {
        *enabled = foc->enabled;
    }
    return 0;
}

int nd_bldc_foc_step(nd_bldc_foc_t *foc, const nd_bldc_foc_input_t *input,
                     nd_bldc_foc_output_t *output)
{
    uint32_t faults;
    if (foc == NULL || input == NULL || output == NULL) {
        return -1;
    }
    foc->last_input = *input;
    faults = sample_faults(&foc->config, input);
    foc->fault_mask |= faults;
    if (foc->fault_mask != 0u) {
        foc->duty_u = 0u;
        foc->duty_v = 0u;
        foc->duty_w = 0u;
    } else if (foc->enabled == 0u || foc->target_duty == 0u) {
        foc->duty_u = 0u;
        foc->duty_v = 0u;
        foc->duty_w = 0u;
    } else {
        uint16_t angle = (uint16_t)(input->angle_q15 & 0x7FFFu);
        foc->duty_u = phase_duty(angle, 0u, foc->target_duty);
        foc->duty_v = phase_duty(angle, 10923u, foc->target_duty);
        foc->duty_w = phase_duty(angle, 21845u, foc->target_duty);
    }
    output->duty_u = foc->duty_u;
    output->duty_v = foc->duty_v;
    output->duty_w = foc->duty_w;
    output->fault_mask = foc->fault_mask;
    return 0;
}

int nd_bldc_foc_clear_fault(nd_bldc_foc_t *foc,
                            const nd_bldc_foc_input_t *current_input)
{
    if (foc == NULL || current_input == NULL) {
        return -1;
    }
    if (sample_faults(&foc->config, current_input) != 0u) {
        return -1;
    }
    foc->last_input = *current_input;
    foc->fault_mask = 0u;
    return 0;
}

uint32_t nd_bldc_foc_fault_mask(const nd_bldc_foc_t *foc)
{
    return foc == NULL ? 0u : foc->fault_mask;
}

int nd_bldc_foc_status(const nd_bldc_foc_t *foc,
                       nd_bldc_foc_status_t *status)
{
    if (foc == NULL || status == NULL) {
        return -1;
    }
    status->current_ma = foc->last_input.i_peak_ma;
    status->bus_mv = foc->last_input.v_bus_mv;
    status->temp_c = foc->last_input.temp_c;
    status->speed_rpm = foc->last_input.speed_rpm;
    status->target_duty = foc->target_duty;
    status->duty_u = foc->duty_u;
    status->duty_v = foc->duty_v;
    status->duty_w = foc->duty_w;
    status->fault_mask = foc->fault_mask;
    status->enabled = foc->enabled;
    return 0;
}
