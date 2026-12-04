#include "unity.h"

#include "domains/metering/metering.h"

static metering_storage_t storage;
static metering_storage_t other_storage;
static metering_config_t config;

void setUp(void)
{
    config.meter_const = 2000;
    config.cal_word = ND_CAL_ADD_POS | ND_CAL_ADD_NEG;
    config.save_step = 200;
}

void tearDown(void) {}

static void test_init_uses_caller_storage(void)
{
    metering_state_t *state = metering_init(&storage, &config);

    TEST_ASSERT_NOT_NULL(state);
    TEST_ASSERT_EQUAL_PTR(metering_of(&storage), state);
}

static void test_init_rejects_missing_inputs(void)
{
    TEST_ASSERT_NULL(metering_init(NULL, &config));
    TEST_ASSERT_NULL(metering_init(&storage, NULL));
}

static void test_aggregate_accumulates_and_reads(void)
{
    metering_state_t *state = metering_init(&storage, &config);

    metering_add_pulses(state, ND_ENERGY_FORWARD, 0, 4000);

    TEST_ASSERT_EQUAL_INT64(200, metering_read(state, ND_ENERGY_FORWARD, 0,
                                               ND_ENERGY_RES_0_01_KWH));
}

static void test_export_import_roundtrip(void)
{
    metering_state_t *source = metering_init(&storage, &config);
    metering_add_pulses(source, ND_ENERGY_FORWARD, 4, 4020);

    nd_metering_snapshot_t snapshot;
    metering_export(source, &snapshot);

    metering_state_t *target = metering_init(&other_storage, &config);
    metering_import(target, &snapshot);

    TEST_ASSERT_EQUAL_INT64(metering_read(source, ND_ENERGY_FORWARD, 4,
                                          ND_ENERGY_RES_0_0001_KWH),
                            metering_read(target, ND_ENERGY_FORWARD, 4,
                                          ND_ENERGY_RES_0_0001_KWH));
}

static void test_clear_and_set_total(void)
{
    metering_state_t *state = metering_init(&storage, &config);
    metering_add_pulses(state, ND_ENERGY_FORWARD, 2, 4000);

    metering_clear(state);
    TEST_ASSERT_EQUAL_INT64(0, metering_read(state, ND_ENERGY_FORWARD, 0,
                                             ND_ENERGY_RES_0_01_KWH));

    metering_set_total(state, ND_ENERGY_FORWARD, 1234);
    TEST_ASSERT_EQUAL_INT64(1234, metering_read(state, ND_ENERGY_FORWARD, 0,
                                                ND_ENERGY_RES_0_01_KWH));
}

static void test_configure_updates_the_energy_parameters(void)
{
    metering_state_t *state = metering_init(&storage, &config);

    metering_config_t changed = config;
    changed.meter_const = 1000;
    metering_configure(state, &changed);
    metering_add_pulses(state, ND_ENERGY_FORWARD, 0, 20);
    TEST_ASSERT_EQUAL_INT64(2, metering_read(state, ND_ENERGY_FORWARD, 0,
                                             ND_ENERGY_RES_0_01_KWH));

    metering_configure(state, NULL);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_init_uses_caller_storage);
    RUN_TEST(test_init_rejects_missing_inputs);
    RUN_TEST(test_aggregate_accumulates_and_reads);
    RUN_TEST(test_export_import_roundtrip);
    RUN_TEST(test_clear_and_set_total);
    RUN_TEST(test_configure_updates_the_energy_parameters);
    return UNITY_END();
}
