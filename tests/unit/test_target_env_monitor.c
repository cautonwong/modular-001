#include "unity.h"

#include <stdint.h>
#include <string.h>

#include "components/profiles/env_modbus/nd_env_modbus_table.h"
#include "domains/sensor/env_monitor.h"
#include "targets/sensor/env_monitor/app/app_core.h"
#include "targets/sensor/env_monitor/board/env_board.h"

static nd_env_monitor_config_t default_config(void)
{
    nd_env_monitor_config_t config = {
        .temp_high_mc = 40000,
        .temp_low_mc = 5000,
        .humidity_high_mp = 80000,
        .humidity_low_mp = 20000,
        .pressure_high_mpa = 108000000,
        .pressure_low_mpa = 95000000,
        .hysteresis_milli = 1000,
        .debounce_samples = 2u,
    };
    return config;
}

static nd_env_monitor_input_t safe_input(void)
{
    nd_env_monitor_input_t input = {
        .temp_mc = 25000,
        .humidity_mp = 50000,
        .pressure_mpa = 101325000,
        .sample_valid = 1u,
    };
    return input;
}

static void test_domain_threshold_alarm_latch_and_clear(void)
{
    nd_env_monitor_config_t config = default_config();
    nd_env_monitor_storage_t storage;
    nd_env_monitor_status_t status;
    nd_env_monitor_input_t input = safe_input();
    nd_env_monitor_config_t bad = default_config();

    TEST_ASSERT_NULL(nd_env_monitor_init(NULL, &config));
    TEST_ASSERT_NULL(nd_env_monitor_init(&storage, NULL));
    bad.debounce_samples = 0u;
    TEST_ASSERT_NULL(nd_env_monitor_init(&storage, &bad));
    bad = default_config();
    bad.temp_low_mc = bad.temp_high_mc;
    TEST_ASSERT_NULL(nd_env_monitor_init(&storage, &bad));
    bad = default_config();
    bad.hysteresis_milli = -1;
    TEST_ASSERT_NULL(nd_env_monitor_init(&storage, &bad));

    nd_env_monitor_t *mon = nd_env_monitor_init(&storage, &config);
    TEST_ASSERT_NOT_NULL(mon);
    TEST_ASSERT_EQUAL_INT(-1, nd_env_monitor_step(NULL, &input, &status));
    TEST_ASSERT_EQUAL_INT(-1, nd_env_monitor_step(mon, NULL, &status));
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_step(mon, &input, &status));
    TEST_ASSERT_EQUAL_UINT32(0u, status.alarm_mask);
    TEST_ASSERT_EQUAL_UINT32(0u, status.latched_mask);
    TEST_ASSERT_EQUAL_UINT32(1u, status.samples);
    TEST_ASSERT_EQUAL_INT32(25000, status.temp_mc);

    /* High temperature alarm debounces over two samples and latches. */
    input.temp_mc = 41000;
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_step(mon, &input, &status));
    TEST_ASSERT_EQUAL_UINT32(0u, status.alarm_mask & ND_ENV_ALARM_TEMP_HIGH);
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_step(mon, &input, &status));
    TEST_ASSERT_EQUAL_UINT32(ND_ENV_ALARM_TEMP_HIGH,
                             status.alarm_mask & ND_ENV_ALARM_TEMP_HIGH);
    TEST_ASSERT_EQUAL_UINT32(ND_ENV_ALARM_TEMP_HIGH,
                             status.latched_mask & ND_ENV_ALARM_TEMP_HIGH);
    /* Safe clear refuses while the condition is still active. */
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_clear_alarms(mon, &input));
    TEST_ASSERT_EQUAL_UINT32(ND_ENV_ALARM_TEMP_HIGH,
                             nd_env_monitor_latched_mask(mon));

    /* Inside the hysteresis band the active alarm stays asserted. */
    input.temp_mc = 39500;
    for (uint8_t i = 0u; i < 4u; i++) {
        TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_step(mon, &input, &status));
    }
    TEST_ASSERT_EQUAL_UINT32(ND_ENV_ALARM_TEMP_HIGH,
                             status.alarm_mask & ND_ENV_ALARM_TEMP_HIGH);
    /* Once released for the debounce window the active bit clears but the
     * latch stays until the caller clears it. */
    input.temp_mc = 38000;
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_step(mon, &input, &status));
    TEST_ASSERT_EQUAL_UINT32(ND_ENV_ALARM_TEMP_HIGH,
                             status.alarm_mask & ND_ENV_ALARM_TEMP_HIGH);
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_step(mon, &input, &status));
    TEST_ASSERT_EQUAL_UINT32(0u, status.alarm_mask & ND_ENV_ALARM_TEMP_HIGH);
    TEST_ASSERT_EQUAL_UINT32(ND_ENV_ALARM_TEMP_HIGH,
                             status.latched_mask & ND_ENV_ALARM_TEMP_HIGH);
    TEST_ASSERT_EQUAL_INT(1, nd_env_monitor_clear_alarms(mon, NULL));
    TEST_ASSERT_EQUAL_UINT32(0u, nd_env_monitor_latched_mask(mon));

    /* Low humidity and high pressure threshold directions. */
    input = safe_input();
    input.humidity_mp = 10000;
    input.pressure_mpa = 110000000;
    for (uint8_t i = 0u; i < 2u; i++) {
        TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_step(mon, &input, &status));
    }
    TEST_ASSERT_EQUAL_UINT32(ND_ENV_ALARM_HUM_LOW,
                             status.alarm_mask & ND_ENV_ALARM_HUM_LOW);
    TEST_ASSERT_EQUAL_UINT32(ND_ENV_ALARM_PRESS_HIGH,
                             status.alarm_mask & ND_ENV_ALARM_PRESS_HIGH);

    /* Invalid samples raise the sensor alarm; recovery clears only active. */
    input = safe_input();
    input.sample_valid = 0u;
    for (uint8_t i = 0u; i < 2u; i++) {
        TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_step(mon, &input, &status));
    }
    TEST_ASSERT_EQUAL_UINT32(ND_ENV_ALARM_SENSOR,
                             status.alarm_mask & ND_ENV_ALARM_SENSOR);
    TEST_ASSERT_EQUAL_UINT32(ND_ENV_ALARM_SENSOR,
                             status.latched_mask & ND_ENV_ALARM_SENSOR);
    input = safe_input();
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_step(mon, &input, &status));
    TEST_ASSERT_EQUAL_UINT32(0u, status.alarm_mask & ND_ENV_ALARM_SENSOR);
    TEST_ASSERT_EQUAL_UINT32(ND_ENV_ALARM_SENSOR,
                             status.latched_mask & ND_ENV_ALARM_SENSOR);

    int32_t value = 0;
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_get_threshold(
                                 mon, ND_ENV_METRIC_TEMP, 1u, &value));
    TEST_ASSERT_EQUAL_INT32(40000, value);
    TEST_ASSERT_EQUAL_INT(-1, nd_env_monitor_set_threshold(
                                 mon, ND_ENV_METRIC_TEMP, 1u, 4000));
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_set_threshold(
                                 mon, ND_ENV_METRIC_TEMP, 1u, 45000));
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_get_threshold(
                                 mon, ND_ENV_METRIC_TEMP, 1u, &value));
    TEST_ASSERT_EQUAL_INT32(45000, value);
    TEST_ASSERT_EQUAL_INT(-1, nd_env_monitor_set_debounce(mon, 0u));
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_set_debounce(mon, 3u));
    uint32_t debounce = 0u;
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_get_debounce(mon, &debounce));
    TEST_ASSERT_EQUAL_UINT32(3u, debounce);
}

static void test_domain_extreme_threshold_hysteresis_boundaries(void)
{
    nd_env_monitor_storage_t storage;
    nd_env_monitor_status_t status;
    nd_env_monitor_input_t input = safe_input();
    nd_env_monitor_config_t high_near_min = default_config();
    nd_env_monitor_config_t low_near_max = default_config();

    /* High limit near INT32_MIN with positive hysteresis: old int32
     * limit - hysteresis underflowed. */
    high_near_min.temp_low_mc = INT32_MIN;
    high_near_min.temp_high_mc = INT32_MIN + 500;
    high_near_min.hysteresis_milli = 1000;
    high_near_min.debounce_samples = 1u;
    nd_env_monitor_t *mon = nd_env_monitor_init(&storage, &high_near_min);
    TEST_ASSERT_NOT_NULL(mon);
    input.temp_mc = INT32_MIN + 500;
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_step(mon, &input, &status));
    TEST_ASSERT_EQUAL_UINT32(ND_ENV_ALARM_TEMP_HIGH,
                             status.alarm_mask & ND_ENV_ALARM_TEMP_HIGH);
    input.temp_mc = INT32_MIN;
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_step(mon, &input, &status));
    TEST_ASSERT_EQUAL_UINT32(ND_ENV_ALARM_TEMP_LOW,
                             status.alarm_mask & ND_ENV_ALARM_TEMP_LOW);

    /* Low limit near INT32_MAX with positive hysteresis: old int32
     * limit + hysteresis overflowed. */
    low_near_max.temp_low_mc = INT32_MAX - 500;
    low_near_max.temp_high_mc = INT32_MAX;
    low_near_max.hysteresis_milli = 1000;
    low_near_max.debounce_samples = 1u;
    mon = nd_env_monitor_init(&storage, &low_near_max);
    TEST_ASSERT_NOT_NULL(mon);
    input.temp_mc = INT32_MAX - 500;
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_step(mon, &input, &status));
    TEST_ASSERT_EQUAL_UINT32(ND_ENV_ALARM_TEMP_LOW,
                             status.alarm_mask & ND_ENV_ALARM_TEMP_LOW);
    input.temp_mc = INT32_MAX;
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_step(mon, &input, &status));
    TEST_ASSERT_EQUAL_UINT32(ND_ENV_ALARM_TEMP_HIGH,
                             status.alarm_mask & ND_ENV_ALARM_TEMP_HIGH);
}

static void test_modbus_register_table_and_bounds(void)
{
    nd_env_monitor_config_t config = default_config();
    nd_env_monitor_storage_t storage;
    nd_env_monitor_input_t input = safe_input();
    nd_env_monitor_status_t status;
    uint16_t value = 0u;

    nd_env_monitor_t *mon = nd_env_monitor_init(&storage, &config);
    TEST_ASSERT_NOT_NULL(mon);
    TEST_ASSERT_EQUAL_UINT16(14u, nd_env_modbus_table_count());
    TEST_ASSERT_EQUAL_INT(-1, nd_env_modbus_read(NULL, 0x0000u, &value));
    TEST_ASSERT_EQUAL_INT(-1, nd_env_modbus_read(mon, 0x0000u, NULL));
    TEST_ASSERT_EQUAL_INT(-1, nd_env_modbus_read(mon, 0x00FFu, &value));
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_step(mon, &input, &status));
    TEST_ASSERT_EQUAL_INT(0, nd_env_modbus_read(mon, 0x0000u, &value));
    TEST_ASSERT_EQUAL_UINT16(4250u, value);
    TEST_ASSERT_EQUAL_INT(0, nd_env_modbus_read(mon, 0x0001u, &value));
    TEST_ASSERT_EQUAL_UINT16(500u, value);
    TEST_ASSERT_EQUAL_INT(0, nd_env_modbus_read(mon, 0x0002u, &value));
    TEST_ASSERT_EQUAL_UINT16(10132u, value);
    TEST_ASSERT_EQUAL_INT(0, nd_env_modbus_read(mon, 0x0016u, &value));
    TEST_ASSERT_EQUAL_UINT16(1000u, value);
    TEST_ASSERT_EQUAL_INT(0, nd_env_modbus_read(mon, 0x0017u, &value));
    TEST_ASSERT_EQUAL_UINT16(2u, value);

    /* Threshold write scales back to millidegrees and rejects a crossed pair. */
    TEST_ASSERT_EQUAL_INT(0, nd_env_modbus_write(mon, 0x0010u, 4500u));
    int32_t threshold = 0;
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_get_threshold(
                                 mon, ND_ENV_METRIC_TEMP, 1u, &threshold));
    TEST_ASSERT_EQUAL_INT32(50000, threshold);
    TEST_ASSERT_EQUAL_INT(0, nd_env_modbus_read(mon, 0x0010u, &value));
    TEST_ASSERT_EQUAL_UINT16(4500u, value);
    TEST_ASSERT_EQUAL_INT(-1, nd_env_modbus_write(mon, 0x0010u, 9000u));
    TEST_ASSERT_EQUAL_INT(-1, nd_env_modbus_write(mon, 0x0010u, 4000u));
    TEST_ASSERT_EQUAL_INT(-1, nd_env_modbus_write(mon, 0x0000u, 1u));
    TEST_ASSERT_EQUAL_INT(-1, nd_env_modbus_write(mon, 0x00FFu, 1u));
    TEST_ASSERT_EQUAL_INT(-1, nd_env_modbus_write(NULL, 0x0010u, 4500u));
    TEST_ASSERT_EQUAL_INT(-1, nd_env_modbus_write(mon, 0x0017u, 0u));

    /* Latched alarm can only be cleared once the active condition is gone. */
    input.temp_mc = 55000;
    for (uint8_t i = 0u; i < 2u; i++) {
        TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_step(mon, &input, &status));
    }
    TEST_ASSERT_EQUAL_INT(0, nd_env_modbus_read(mon, 0x0003u, &value));
    TEST_ASSERT_NOT_EQUAL(0u, value & ND_ENV_ALARM_TEMP_HIGH);
    TEST_ASSERT_EQUAL_INT(-1, nd_env_modbus_write(mon, 0x001Fu, 1u));
    input.temp_mc = 25000;
    for (uint8_t i = 0u; i < 2u; i++) {
        TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_step(mon, &input, &status));
    }
    TEST_ASSERT_EQUAL_INT(0, nd_env_modbus_read(mon, 0x0004u, &value));
    TEST_ASSERT_NOT_EQUAL(0u, value & ND_ENV_ALARM_TEMP_HIGH);
    TEST_ASSERT_EQUAL_INT(0, nd_env_modbus_write(mon, 0x001Fu, 1u));
    TEST_ASSERT_EQUAL_INT(0, nd_env_modbus_read(mon, 0x0004u, &value));
    TEST_ASSERT_EQUAL_UINT16(0u, value);
}

static void test_app_core_ads_oled_jitter_sample_and_diag(void)
{
    nd_env_monitor_config_t config = default_config();
    nd_env_board_state_t board;
    nd_env_monitor_app_storage_t storage;
    nd_env_monitor_status_t status;
    nd_sample_block_desc_t desc;

    nd_env_board_init(&board);
    TEST_ASSERT_NULL(nd_env_board_ads_bus(NULL));
    TEST_ASSERT_NULL(nd_env_board_oled_bus(NULL));
    nd_env_board_set_sample(&board, 1234);
    TEST_ASSERT_NULL(nd_env_monitor_app_init(NULL, &config, &board));
    TEST_ASSERT_NULL(nd_env_monitor_app_init(&storage, NULL, &board));
    TEST_ASSERT_NULL(nd_env_monitor_app_init(&storage, &config, NULL));
    nd_env_monitor_app_t *app =
        nd_env_monitor_app_init(&storage, &config, &board);
    TEST_ASSERT_NOT_NULL(app);
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_app_step(app, 0u, &status));
    TEST_ASSERT_EQUAL_INT(1, nd_env_monitor_app_step(app, 5000u, &status));
    for (uint32_t i = 1u; i < 5u; i++) {
        TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_app_step(
                                     app, i * 10000u, &status));
    }
    TEST_ASSERT_EQUAL_UINT32(5u, status.samples);
    TEST_ASSERT_EQUAL_INT32(34640, status.temp_mc);
    TEST_ASSERT_EQUAL_UINT32(0u, status.alarm_mask);
    TEST_ASSERT_TRUE(nd_env_board_ads_txns(&board) > 0u);
    TEST_ASSERT_TRUE(nd_env_board_oled_cmds(&board) >= 3u);
    TEST_ASSERT_TRUE(nd_env_board_oled_chunks(&board) >= 1u);

    TEST_ASSERT_EQUAL_INT(1, nd_env_monitor_app_take_sample(app, &desc));
    TEST_ASSERT_EQUAL_UINT16(1u, desc.sample_count);
    TEST_ASSERT_EQUAL_UINT32(100u, desc.sample_rate_hz);
    uint32_t alarm = 1u;
    TEST_ASSERT_EQUAL_INT(1, nd_env_monitor_app_latest_alarm(app, &alarm));
    TEST_ASSERT_EQUAL_UINT32(0u, alarm);

    nd_jitter_hist_t hist;
    TEST_ASSERT_EQUAL_INT(-1, nd_env_monitor_app_jitter(app, NULL));
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_app_jitter(app, &hist));
    TEST_ASSERT_EQUAL_UINT32(5u, hist.samples);
    TEST_ASSERT_EQUAL_UINT32(1000u, hist.budget_us);
    char text[96];
    TEST_ASSERT_TRUE(nd_jitter_hist_dump(&hist, text, sizeof(text)) > 0);

    nd_rt_cycle_stats_t cycle;
    nd_rt_crit_stats_t crit;
    TEST_ASSERT_EQUAL_INT(-1, nd_env_monitor_app_timing(app, NULL, &crit));
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_app_timing(app, &cycle, &crit));
    TEST_ASSERT_EQUAL_UINT32(5u, cycle.invocations);
    TEST_ASSERT_EQUAL_UINT32(5u, crit.invocations);
    TEST_ASSERT_EQUAL_UINT32(0u, crit.unbalanced);

    char diag[96];
    TEST_ASSERT_TRUE(nd_env_monitor_app_diag_dump(app, diag,
                                                  sizeof(diag)) > 0u);

    /* A hot sensor sample raises the high alarm after the debounce window. */
    nd_env_board_set_sample(&board, 2000);
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_app_step(app, 50000u, &status));
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_app_step(app, 60000u, &status));
    TEST_ASSERT_EQUAL_UINT32(ND_ENV_ALARM_TEMP_HIGH,
                             status.latched_mask & ND_ENV_ALARM_TEMP_HIGH);
    uint16_t value = 0u;
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_app_modbus_read(
                                 app, 0x0004u, &value));
    TEST_ASSERT_NOT_EQUAL(0u, value & ND_ENV_ALARM_TEMP_HIGH);
    TEST_ASSERT_EQUAL_INT(0, nd_env_monitor_app_modbus_write(
                                 app, 0x0010u, 5000u));
    TEST_ASSERT_EQUAL_INT(-1, nd_env_monitor_app_modbus_read(
                                 NULL, 0x0000u, &value));
    TEST_ASSERT_EQUAL_INT(-1, nd_env_monitor_app_modbus_write(
                                 NULL, 0x0010u, 4500u));
}

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_domain_threshold_alarm_latch_and_clear);
    RUN_TEST(test_domain_extreme_threshold_hysteresis_boundaries);
    RUN_TEST(test_modbus_register_table_and_bounds);
    RUN_TEST(test_app_core_ads_oled_jitter_sample_and_diag);
    return UNITY_END();
}
