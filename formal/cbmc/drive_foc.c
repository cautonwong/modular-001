/*
 * Symbolic CBMC proof for the BLDC FOC hard protections. Configuration,
 * angle, target duty and all physical samples are nondeterministic symbols
 * constrained only by the public contract. The proof covers every positive
 * current limit (including negative/INT32_MIN currents), every temperature
 * limit, every stall limit, one-step zeroing, latching while uncleared,
 * rejection of unsafe clears, and recovery only after a safe clear.
 */
#include <stddef.h>
#include <stdint.h>

#include "domains/drive/bldc_foc.c"

int nondet_int(void);
unsigned int nondet_uint(void);

static int32_t nondet_int32(void)
{
    return (int32_t)nondet_int();
}

static int16_t nondet_int16(void)
{
    int value = nondet_int();
    __CPROVER_assume(value >= -32768 && value <= 32767);
    return (int16_t)value;
}

static uint16_t nondet_uint16(void)
{
    unsigned int value = nondet_uint();
    __CPROVER_assume(value <= 65535u);
    return (uint16_t)value;
}

static void check_symbolic_protection(void)
{
    nd_bldc_foc_storage_t storage;
    nd_bldc_foc_config_t config;
    config.limit_ma = nondet_int32();
    __CPROVER_assume(config.limit_ma > 0);
    config.limit_c = nondet_int16();
    config.stall_limit = nondet_uint16();
    __CPROVER_assume(config.stall_limit > 0u);

    nd_bldc_foc_t *foc = nd_bldc_foc_init(&storage, &config);
    __CPROVER_assert(foc != NULL, "any valid positive-limit config initializes");
    uint16_t target = nondet_uint16();
    __CPROVER_assume(target <= 1000u);
    __CPROVER_assert(nd_bldc_foc_set_target_duty(foc, target) == 0,
                     "target duty within 0..1000 is accepted");
    __CPROVER_assert(nd_bldc_foc_set_enable(foc, 1u) == 0,
                     "enable is accepted");

    uint16_t angle = nondet_uint16();
    int32_t safe_i = nondet_int32();
    __CPROVER_assume(safe_i <= config.limit_ma
                     && safe_i >= -config.limit_ma);
    int16_t safe_t = nondet_int16();
    __CPROVER_assume(safe_t <= config.limit_c);
    uint16_t safe_s = nondet_uint16();
    __CPROVER_assume(safe_s < config.stall_limit);
    nd_bldc_foc_input_t safe_input = {
        .i_peak_ma = safe_i,
        .v_bus_mv = nondet_int32(),
        .temp_c = safe_t,
        .angle_q15 = angle,
        .speed_rpm = nondet_uint16(),
        .stall_ticks = safe_s,
    };
    nd_bldc_foc_output_t output;
    __CPROVER_assert(nd_bldc_foc_step(foc, &safe_input, &output) == 0,
                     "safe symbolic step succeeds");
    __CPROVER_assert(output.fault_mask == 0u,
                     "safe symbolic sample triggers no fault");
    __CPROVER_assert(output.duty_u <= 1000u && output.duty_v <= 1000u
                         && output.duty_w <= 1000u,
                     "normal symbolic duties stay inside 0..1000");

    int32_t bad_i = nondet_int32();
    int16_t bad_t = nondet_int16();
    uint16_t bad_s = nondet_uint16();
    __CPROVER_assume(bad_i > config.limit_ma
                     || bad_i < -config.limit_ma
                     || bad_t > config.limit_c
                     || bad_s >= config.stall_limit);
    uint32_t expected = 0u;
    if (bad_i > config.limit_ma || bad_i < -config.limit_ma) {
        expected |= ND_BLDC_FAULT_OVERCURRENT;
    }
    if (bad_t > config.limit_c) {
        expected |= ND_BLDC_FAULT_OVERTEMP;
    }
    if (bad_s >= config.stall_limit) {
        expected |= ND_BLDC_FAULT_STALL;
    }
    nd_bldc_foc_input_t bad_input = {
        .i_peak_ma = bad_i,
        .v_bus_mv = nondet_int32(),
        .temp_c = bad_t,
        .angle_q15 = nondet_uint16(),
        .speed_rpm = nondet_uint16(),
        .stall_ticks = bad_s,
    };
    __CPROVER_assert(nd_bldc_foc_step(foc, &bad_input, &output) == 0,
                     "fault symbolic step returns status");
    __CPROVER_assert(output.duty_u == 0u && output.duty_v == 0u
                         && output.duty_w == 0u,
                     "any violating symbolic input zeroes all duties in one step");
    __CPROVER_assert(output.fault_mask == expected,
                     "violating symbolic input sets exactly its fault bits");
    __CPROVER_assert((output.fault_mask & expected) == expected,
                     "expected fault bit is latched");

    nd_bldc_foc_input_t follow = {
        .i_peak_ma = nondet_int32(),
        .v_bus_mv = nondet_int32(),
        .temp_c = nondet_int16(),
        .angle_q15 = nondet_uint16(),
        .speed_rpm = nondet_uint16(),
        .stall_ticks = nondet_uint16(),
    };
    __CPROVER_assert(nd_bldc_foc_step(foc, &follow, &output) == 0,
                     "latched step with arbitrary input returns status");
    __CPROVER_assert(output.duty_u == 0u && output.duty_v == 0u
                         && output.duty_w == 0u,
                     "latched fault holds duties zero for any later input");
    __CPROVER_assert((output.fault_mask & expected) == expected,
                     "latched fault bit cannot vanish without clear");

    int32_t clear_i = nondet_int32();
    int16_t clear_t = nondet_int16();
    uint16_t clear_s = nondet_uint16();
    __CPROVER_assume(clear_i > config.limit_ma
                     || clear_i < -config.limit_ma
                     || clear_t > config.limit_c
                     || clear_s >= config.stall_limit);
    nd_bldc_foc_input_t unsafe_clear = {
        .i_peak_ma = clear_i,
        .v_bus_mv = nondet_int32(),
        .temp_c = clear_t,
        .angle_q15 = nondet_uint16(),
        .speed_rpm = nondet_uint16(),
        .stall_ticks = clear_s,
    };
    __CPROVER_assert(nd_bldc_foc_clear_fault(foc, &unsafe_clear) == -1,
                     "unsafe symbolic clear is rejected");
    __CPROVER_assert(nd_bldc_foc_step(foc, &safe_input, &output) == 0,
                     "step after rejected clear runs");
    __CPROVER_assert(output.duty_u == 0u && output.duty_v == 0u
                         && output.duty_w == 0u,
                     "rejected clear leaves duties locked at zero");
    __CPROVER_assert(nd_bldc_foc_clear_fault(foc, &safe_input) == 0,
                     "safe symbolic clear succeeds");
    __CPROVER_assert(nd_bldc_foc_step(foc, &safe_input, &output) == 0,
                     "post-clear symbolic step succeeds");
    __CPROVER_assert(output.fault_mask == 0u,
                     "safe clear releases the latched fault");
    __CPROVER_assert(output.duty_u <= 1000u && output.duty_v <= 1000u
                         && output.duty_w <= 1000u,
                     "post-clear duties remain inside 0..1000");
    __CPROVER_assert(target <= 1u
                         || (output.duty_u | output.duty_v | output.duty_w) != 0u,
                     "post-clear enabled target resumes non-zero output");
}

int main(void)
{
    check_symbolic_protection();
    return 0;
}
