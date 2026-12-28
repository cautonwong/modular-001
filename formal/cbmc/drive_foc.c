/*
 * CBMC proof for the BLDC FOC hard protections: overcurrent, overtemperature
 * and stall force all three duties to zero in one step and stay latched until
 * an explicit clear with currently safe physical samples.
 */
#include <stddef.h>
#include <stdint.h>

#include "domains/drive/bldc_foc.c"

static nd_bldc_foc_input_t safe_input(void)
{
    nd_bldc_foc_input_t input = {
        .i_peak_ma = 50,
        .v_bus_mv = 24000,
        .temp_c = 40,
        .angle_q15 = 2000u,
        .speed_rpm = 1000u,
        .stall_ticks = 0u,
    };
    return input;
}

static void check_fault_latched(uint32_t expected_fault)
{
    nd_bldc_foc_storage_t storage;
    nd_bldc_foc_config_t config = {
        .limit_ma = 100,
        .limit_c = 80,
        .stall_limit = 3u,
    };
    nd_bldc_foc_t *foc = nd_bldc_foc_init(&storage, &config);
    __CPROVER_assert(foc != NULL, "foc initializes");
    __CPROVER_assert(nd_bldc_foc_set_target_duty(foc, 800u) == 0,
                     "target duty accepted");
    __CPROVER_assert(nd_bldc_foc_set_enable(foc, 1u) == 0,
                     "enable accepted");
    nd_bldc_foc_input_t input = safe_input();
    nd_bldc_foc_output_t output;
    __CPROVER_assert(nd_bldc_foc_step(foc, &input, &output) == 0,
                     "safe step runs");
    __CPROVER_assert(output.fault_mask == 0u, "safe sample has no fault");
    __CPROVER_assert((output.duty_u | output.duty_v | output.duty_w) != 0u,
                     "safe enabled output is non-zero");
    __CPROVER_assert(output.duty_u <= 1000u && output.duty_v <= 1000u
                         && output.duty_w <= 1000u,
                     "duties stay inside 0..1000 permille");
    if (expected_fault == ND_BLDC_FAULT_OVERCURRENT) {
        input.i_peak_ma = 101;
    } else if (expected_fault == ND_BLDC_FAULT_OVERTEMP) {
        input.temp_c = 81;
    } else {
        input.stall_ticks = 3u;
    }
    __CPROVER_assert(nd_bldc_foc_step(foc, &input, &output) == 0,
                     "fault step returns status");
    __CPROVER_assert(output.duty_u == 0u && output.duty_v == 0u
                         && output.duty_w == 0u,
                     "fault forces all duties to zero in one step");
    __CPROVER_assert((output.fault_mask & expected_fault) != 0u,
                     "fault bit is latched");
    input = safe_input();
    __CPROVER_assert(nd_bldc_foc_step(foc, &input, &output) == 0,
                     "post-fault safe step runs");
    __CPROVER_assert(output.duty_u == 0u && output.duty_v == 0u
                         && output.duty_w == 0u,
                     "latched fault keeps duties zero");
    __CPROVER_assert((output.fault_mask & expected_fault) != 0u,
                     "fault stays latched without clear");
    nd_bldc_foc_input_t unsafe = safe_input();
    unsafe.i_peak_ma = 101;
    __CPROVER_assert(nd_bldc_foc_clear_fault(foc, &unsafe) == -1,
                     "unsafe clear is rejected");
    __CPROVER_assert(nd_bldc_foc_step(foc, &input, &output) == 0,
                     "step after rejected clear runs");
    __CPROVER_assert(output.duty_u == 0u && output.duty_v == 0u
                         && output.duty_w == 0u,
                     "rejected clear leaves duty locked at zero");
    __CPROVER_assert(nd_bldc_foc_clear_fault(foc, &input) == 0,
                     "safe clear succeeds");
    __CPROVER_assert(nd_bldc_foc_step(foc, &input, &output) == 0,
                     "post-clear step runs");
    __CPROVER_assert(output.fault_mask == 0u, "clear releases fault");
    __CPROVER_assert((output.duty_u | output.duty_v | output.duty_w) != 0u,
                     "post-clear output resumes");
}

int main(void)
{
    check_fault_latched(ND_BLDC_FAULT_OVERCURRENT);
    check_fault_latched(ND_BLDC_FAULT_OVERTEMP);
    check_fault_latched(ND_BLDC_FAULT_STALL);
    return 0;
}
