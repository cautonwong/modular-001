#include "unity.h"

#include <string.h>

#include "domains/metering/metering.h"
#include "components/profiles/stategrid_single/persistence/legacy_energy_codec.h"

/*
 * Host composition root: the caller's static storage plays the role the target
 * memory map plays on the meter, and the metering aggregate is wired exactly
 * as targets do.
 */
static metering_storage_t storage;
static metering_storage_t restored_storage;
static metering_config_t config;

void setUp(void)
{
    config.meter_const = 2000;
    config.cal_word = ND_CAL_ADD_POS | ND_CAL_ADD_NEG;
    config.save_step = 200;
}

void tearDown(void) {}

static void test_wiring_storage_to_aggregate(void)
{
    metering_state_t *state = metering_init(&storage, &config);
    TEST_ASSERT_NOT_NULL(state);
    TEST_ASSERT_EQUAL_PTR(metering_of(&storage), state);

    metering_add_pulses(state, ND_ENERGY_FORWARD, 1, 4000);
    TEST_ASSERT_EQUAL_INT64(200, metering_read(state, ND_ENERGY_FORWARD, 1,
                                               ND_ENERGY_RES_0_01_KWH));
}

static void test_persistence_roundtrip_through_legacy_bytes(void)
{
    metering_state_t *source = metering_init(&storage, &config);
    metering_add_pulses(source, ND_ENERGY_FORWARD, 3, 4017);
    metering_add_pulses(source, ND_ENERGY_REVERSE, 2, 37);

    nd_metering_snapshot_t snapshot;
    metering_export(source, &snapshot);

    legacy_energy_record_t record;
    memset(&record, 0, sizeof(record));
    legacy_energy_encode(&snapshot, &record);

    nd_metering_snapshot_t decoded;
    legacy_energy_decode(&record, &decoded);

    metering_state_t *restored =
        metering_init(&restored_storage, &config);
    metering_import(restored, &decoded);

    TEST_ASSERT_EQUAL_INT64(metering_read(source, ND_ENERGY_FORWARD, 3,
                                          ND_ENERGY_RES_0_0001_KWH),
                            metering_read(restored, ND_ENERGY_FORWARD, 3,
                                          ND_ENERGY_RES_0_0001_KWH));
    TEST_ASSERT_EQUAL_INT64(metering_read(source, ND_ENERGY_REVERSE, 2,
                                          ND_ENERGY_RES_0_0001_KWH),
                            metering_read(restored, ND_ENERGY_REVERSE, 2,
                                          ND_ENERGY_RES_0_0001_KWH));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_wiring_storage_to_aggregate);
    RUN_TEST(test_persistence_roundtrip_through_legacy_bytes);
    return UNITY_END();
}
