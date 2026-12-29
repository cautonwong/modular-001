#include "unity.h"

#include <stdint.h>
#include <string.h>

#include "targets/drive/bldc_pump/app/app_core.h"
#include "targets/drive/bldc_pump/board/bldc_board.h"

typedef struct {
    uint32_t writes;
    uint32_t reads;
    uint16_t u;
    uint16_t v;
    uint16_t w;
    uint16_t current_ma;
    uint16_t bus_mv;
    uint16_t temp_c;
} fake_bus_t;

static int fake_write(void *ctx, uint16_t u, uint16_t v, uint16_t w)
{
    fake_bus_t *bus = ctx;
    bus->writes++;
    bus->u = u;
    bus->v = v;
    bus->w = w;
    return 0;
}

static int fake_read(void *ctx, uint16_t *current, uint16_t *bus_mv,
                     uint16_t *temp)
{
    fake_bus_t *bus = ctx;
    bus->reads++;
    *current = bus->current_ma;
    *bus_mv = bus->bus_mv;
    *temp = bus->temp_c;
    return 0;
}

static nd_bldc_foc_input_t safe_input(void)
{
    nd_bldc_foc_input_t input = {
        .i_peak_ma = 120,
        .v_bus_mv = 24000,
        .temp_c = 35,
        .angle_q15 = 0u,
        .speed_rpm = 1234u,
        .stall_ticks = 0u,
    };
    return input;
}

static void test_target_bldc_pump_loop_dma_fault_modbus_and_dump(void)
{
    fake_bus_t fake = {0};
    fake.current_ma = 120u;
    fake.bus_mv = 24000u;
    fake.temp_c = 35u;
    nd_pwm_adc_sync_config_t pwm_config = {
        .bus = {.ctx = &fake, .write_pwm = fake_write,
                .read_adc = fake_read},
    };
    nd_bldc_foc_config_t foc_config = {
        .limit_ma = 1000,
        .limit_c = 80,
        .stall_limit = 3u,
    };
    nd_bldc_pump_storage_t storage;
    TEST_ASSERT_NULL(nd_bldc_pump_init(NULL, &foc_config, &pwm_config));
    nd_bldc_pump_t *pump = nd_bldc_pump_init(&storage, &foc_config,
                                             &pwm_config);
    TEST_ASSERT_NOT_NULL(pump);
    uint16_t value = 0u;
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_modbus_write(pump, 0x0000u, 600u,
                                                       NULL));
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_modbus_read(pump, 0x0000u, &value));
    TEST_ASSERT_EQUAL_UINT16(600u, value);
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_modbus_write(pump, 0x0009u, 1u,
                                                       NULL));
    TEST_ASSERT_EQUAL_INT(-1, nd_bldc_pump_modbus_write(pump, 0x0009u, 2u,
                                                        NULL));
    TEST_ASSERT_EQUAL_INT(-1, nd_bldc_pump_modbus_write(pump, 0x00FFu, 1u,
                                                        NULL));
    TEST_ASSERT_TRUE(nd_drive_modbus_table_count() >= 8u);

    nd_bldc_foc_input_t input = safe_input();
    nd_bldc_foc_output_t output;
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_step(pump, &input, 0u, &output));
    TEST_ASSERT_TRUE((output.duty_u | output.duty_v | output.duty_w) != 0u);
    TEST_ASSERT_TRUE(output.duty_u <= 1000u && output.duty_v <= 1000u
                     && output.duty_w <= 1000u);
    TEST_ASSERT_EQUAL_UINT16(output.duty_u, fake.u);
    TEST_ASSERT_EQUAL_UINT32(1u, fake.writes);
    TEST_ASSERT_EQUAL_UINT32(1u, fake.reads);
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_modbus_read(pump, 0x0001u, &value));
    TEST_ASSERT_EQUAL_UINT16(1234u, value);
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_modbus_read(pump, 0x0002u, &value));
    TEST_ASSERT_EQUAL_UINT16(24000u, value);
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_modbus_read(pump, 0x0003u, &value));
    TEST_ASSERT_EQUAL_UINT16(120u, value);
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_modbus_read(pump, 0x0004u, &value));
    TEST_ASSERT_EQUAL_UINT16(35u, value);
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_modbus_read(pump, 0x0005u, &value));
    TEST_ASSERT_EQUAL_UINT16(output.duty_u, value);
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_modbus_read(pump, 0x0008u, &value));
    TEST_ASSERT_EQUAL_UINT16(0u, value);

    nd_sample_block_desc_t desc;
    TEST_ASSERT_EQUAL_INT(1, nd_bldc_pump_take_sample(pump, &desc));
    TEST_ASSERT_EQUAL_UINT32(0u, desc.seq);
    TEST_ASSERT_EQUAL_UINT32(0x20000000u, desc.buffer_addr);
    TEST_ASSERT_EQUAL_UINT16(25000u, desc.sample_rate_hz);

    input.i_peak_ma = 1500;
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_step(pump, &input, 40u, &output));
    TEST_ASSERT_EQUAL_UINT32(0u, output.duty_u);
    TEST_ASSERT_EQUAL_UINT32(0u, output.duty_v);
    TEST_ASSERT_EQUAL_UINT32(0u, output.duty_w);
    TEST_ASSERT_TRUE((output.fault_mask & ND_BLDC_FAULT_OVERCURRENT) != 0u);
    TEST_ASSERT_EQUAL_INT(1, nd_bldc_pump_pwm_tripped(pump));
    TEST_ASSERT_EQUAL_UINT16(0u, fake.u);
    TEST_ASSERT_EQUAL_UINT16(0u, fake.v);
    TEST_ASSERT_EQUAL_UINT16(0u, fake.w);
    TEST_ASSERT_EQUAL_UINT32(2u, fake.writes);
    uint32_t latest = 0u;
    TEST_ASSERT_EQUAL_INT(1, nd_bldc_pump_take_latest(pump, &latest));
    TEST_ASSERT_UINT32_WITHIN(0u, 1u, latest);

    input = safe_input();
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_step(pump, &input, 80u, &output));
    TEST_ASSERT_EQUAL_UINT32(0u, output.duty_u);
    TEST_ASSERT_EQUAL_UINT32(0u, output.duty_v);
    TEST_ASSERT_EQUAL_UINT32(0u, output.duty_w);
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_modbus_read(pump, 0x0008u, &value));
    TEST_ASSERT_TRUE((value & ND_BLDC_FAULT_OVERCURRENT) != 0u);
    nd_bldc_foc_input_t unsafe = safe_input();
    unsafe.i_peak_ma = 1500;
    TEST_ASSERT_EQUAL_INT(-1, nd_bldc_pump_modbus_write(pump, 0x000Au, 1u,
                                                        &unsafe));
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_modbus_write(pump, 0x000Au, 1u,
                                                       &input));
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_pwm_tripped(pump));
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_step(pump, &input, 120u, &output));
    TEST_ASSERT_TRUE((output.duty_u | output.duty_v | output.duty_w) != 0u);
    TEST_ASSERT_EQUAL_UINT32(0u, output.fault_mask);

    nd_rt_cycle_stats_t cycle;
    nd_rt_crit_stats_t crit;
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_timing_stats(pump, &cycle, &crit));
    TEST_ASSERT_EQUAL_UINT8(0u, cycle.hw_backed);
    TEST_ASSERT_EQUAL_UINT32(4u, cycle.invocations);
    TEST_ASSERT_EQUAL_UINT32(0u, cycle.max_us);
    TEST_ASSERT_EQUAL_UINT32(4u, crit.invocations);
    TEST_ASSERT_EQUAL_UINT32(0u, crit.budget_violations);
    char text[512];
    size_t written = nd_bldc_pump_diag_dump(pump, text, sizeof(text));
    TEST_ASSERT_TRUE(written > 0u);
    TEST_ASSERT_NOT_NULL(strstr(text, "queue[0] depth=8"));
    TEST_ASSERT_NOT_NULL(strstr(text, "handler[0] name=foc_loop"));
}

static void test_target_bldc_pump_negative_overcurrent_including_int32_min(void)
{
    fake_bus_t fake = {0};
    nd_pwm_adc_sync_config_t pwm_config = {
        .bus = {.ctx = &fake, .write_pwm = fake_write,
                .read_adc = fake_read},
    };
    nd_bldc_foc_config_t foc_config = {
        .limit_ma = 1000,
        .limit_c = 80,
        .stall_limit = 3u,
    };
    nd_bldc_pump_storage_t storage;
    nd_bldc_pump_t *pump = nd_bldc_pump_init(&storage, &foc_config,
                                             &pwm_config);
    TEST_ASSERT_NOT_NULL(pump);
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_modbus_write(pump, 0x0000u, 600u,
                                                       NULL));
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_modbus_write(pump, 0x0009u, 1u,
                                                       NULL));
    nd_bldc_foc_input_t input = safe_input();
    nd_bldc_foc_output_t output;
    input.i_peak_ma = -1500;
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_step(pump, &input, 0u, &output));
    TEST_ASSERT_EQUAL_UINT32(0u, output.duty_u);
    TEST_ASSERT_EQUAL_UINT32(0u, output.duty_v);
    TEST_ASSERT_EQUAL_UINT32(0u, output.duty_w);
    TEST_ASSERT_TRUE((output.fault_mask & ND_BLDC_FAULT_OVERCURRENT) != 0u);
    TEST_ASSERT_EQUAL_INT(1, nd_bldc_pump_pwm_tripped(pump));
    input = safe_input();
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_modbus_write(pump,
                                                       ND_DRIVE_REG_CLEAR_FAULT,
                                                       1u, &input));
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_step(pump, &input, 40u, &output));
    TEST_ASSERT_TRUE((output.duty_u | output.duty_v | output.duty_w) != 0u);
    input.i_peak_ma = INT32_MIN;
    TEST_ASSERT_EQUAL_INT(0, nd_bldc_pump_step(pump, &input, 80u, &output));
    TEST_ASSERT_EQUAL_UINT32(0u, output.duty_u);
    TEST_ASSERT_EQUAL_UINT32(0u, output.duty_v);
    TEST_ASSERT_EQUAL_UINT32(0u, output.duty_w);
    TEST_ASSERT_TRUE((output.fault_mask & ND_BLDC_FAULT_OVERCURRENT) != 0u);
}


static void test_target_bldc_pump_board_bus_binding(void)
{
    nd_bldc_board_state_t board;
    uint16_t current = 0u;
    uint16_t bus_mv = 0u;
    uint16_t temp = 0u;

    nd_bldc_board_init(&board);
    nd_bldc_board_set_inputs(&board, 432u, 23000u, 41u);
    const nd_pwm_adc_sync_bus_t *bus = nd_bldc_board_bus(&board);
    TEST_ASSERT_NOT_NULL(bus);
    TEST_ASSERT_EQUAL_INT(0, bus->write_pwm(bus->ctx, 100u, 200u, 300u));
    TEST_ASSERT_EQUAL_UINT16(100u, nd_bldc_board_pwm(&board, 0u));
    TEST_ASSERT_EQUAL_UINT16(200u, nd_bldc_board_pwm(&board, 1u));
    TEST_ASSERT_EQUAL_UINT16(300u, nd_bldc_board_pwm(&board, 2u));
    TEST_ASSERT_EQUAL_UINT16(0u, nd_bldc_board_pwm(&board, 3u));
    TEST_ASSERT_EQUAL_INT(0, bus->read_adc(bus->ctx, &current, &bus_mv,
                                           &temp));
    TEST_ASSERT_EQUAL_UINT16(432u, current);
    TEST_ASSERT_EQUAL_UINT16(23000u, bus_mv);
    TEST_ASSERT_EQUAL_UINT16(41u, temp);
    TEST_ASSERT_NULL(nd_bldc_board_bus(NULL));
    TEST_ASSERT_EQUAL_UINT16(0u, nd_bldc_board_pwm(NULL, 0u));
    TEST_ASSERT_EQUAL_INT(-1, bus->write_pwm(NULL, 1u, 1u, 1u));
    TEST_ASSERT_EQUAL_INT(-1, bus->read_adc(NULL, &current, &bus_mv, &temp));
    TEST_ASSERT_EQUAL_INT(-1, bus->write_pwm(bus->ctx, 1001u, 0u, 0u));
}

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_target_bldc_pump_loop_dma_fault_modbus_and_dump);
    RUN_TEST(test_target_bldc_pump_negative_overcurrent_including_int32_min);
    RUN_TEST(test_target_bldc_pump_board_bus_binding);
    return UNITY_END();
}
