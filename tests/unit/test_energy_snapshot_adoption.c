/* Purpose: the consumer side of the dual-slot snapshot. On an empty store the
 * legacy 172-byte record is adopted exactly once and committed; a torn store
 * is a storage fault, never an invitation to re-adopt stale legacy bytes. */
#include "unity.h"

#include <string.h>

#include "domain/metering/metering.h"
#include "infra/memory/arena.h"
#include "infra/memory/byte_store.h"
#include "infra/storage/block_memory.h"
#include "infra/storage/pulse_snapshot.h"
#include "targets/stategrid_meter/persistence/legacy_energy_codec.h"
#include "targets/stategrid_meter/persistence/legacy_energy_record.h"
#include "targets/stategrid_meter/persistence/legacy_energy_store.h"

#define SNAPSHOT_MEMORY 512u
#define LEGACY_MEMORY 256u
#define LEGACY_BLOCK_OFFSET 0x20u
#define LEGACY_OFFSET (LEGACY_BLOCK_OFFSET + ND_LEGACY_ENERGY_OFFSET_IN_BLOCK)
#define RECORD_BYTES                                                         \
    ND_PULSE_SNAPSHOT_RECORD_BYTES(sizeof(legacy_energy_record_t))
#define RECORD_GENERATION_OFFSET 8u /* magic 4, version 2, bytes 2 */
#define PULSES_PER_STEP 32u
#define METER_CONST 3200u

static uint8_t snapshot_memory[SNAPSHOT_MEMORY];
static uint8_t legacy_memory[LEGACY_MEMORY];
static uint8_t arena_memory[1024];
static nd_block_ram_t snapshot_block;
static nd_byte_store_t legacy_store;
static nd_pulse_snapshot_storage_t snapshot;
static nd_arena_t arena;
static metering_config_t config;

static metering_state_t *new_state(void)
{
    return metering_create(nd_arena_allocator(&arena), &config);
}

static void add_steps(metering_state_t *state, uint32_t steps)
{
    metering_add_pulses(state, ND_ENERGY_FORWARD, 1, steps * PULSES_PER_STEP);
}

static uint32_t forward_steps(metering_state_t *state)
{
    return (uint32_t)metering_read(state, ND_ENERGY_FORWARD, 1,
                                   ND_ENERGY_RES_0_01_KWH);
}

static uint32_t load_u32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8)
         | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

static uint32_t generation_of(uint32_t slot)
{
    return load_u32(snapshot_memory + slot * RECORD_BYTES
                    + RECORD_GENERATION_OFFSET);
}

static void seed_legacy(uint32_t steps)
{
    metering_state_t *source = new_state();
    legacy_energy_record_t record;
    nd_metering_snapshot_t book;

    TEST_ASSERT_NOT_NULL(source);
    add_steps(source, steps);
    metering_export(source, &book);
    memset(&record, 0, sizeof(record));
    legacy_energy_encode(&book, &record);
    legacy_energy_seal(&record);
    TEST_ASSERT_EQUAL_INT(
        0, nd_store_write(nd_byte_store_port(&legacy_store), LEGACY_OFFSET,
                          (const uint8_t *)&record, sizeof(record)));
}

static int commit(metering_state_t *state)
{
    return legacy_energy_persist(nd_pulse_snapshot_port(&snapshot), state);
}

static int restore(metering_state_t *state)
{
    return legacy_energy_restore(nd_pulse_snapshot_port(&snapshot),
                                 nd_byte_store_port(&legacy_store),
                                 LEGACY_OFFSET, state);
}

static void reboot(void)
{
    nd_pulse_snapshot_config_t snapshot_config = {
        .block = nd_block_ram_port(&snapshot_block),
        .offset = 0,
        .blob_bytes = sizeof(legacy_energy_record_t),
    };

    TEST_ASSERT_EQUAL_INT(0,
                          nd_pulse_snapshot_init(&snapshot, &snapshot_config));
}

static int read_record(legacy_energy_record_t *record)
{
    size_t length = 0;
    nd_pulse_status_t status =
        nd_pulse_store_base(nd_pulse_snapshot_port(&snapshot),
                            (uint8_t *)record, sizeof(*record), &length);

    return status == ND_PULSE_OK && length == sizeof(*record) ? 0 : -1;
}

void setUp(void)
{
    memset(snapshot_memory, 0xFF, sizeof(snapshot_memory));
    memset(legacy_memory, 0xFF, sizeof(legacy_memory));
    nd_block_ram_init(&snapshot_block, snapshot_memory, sizeof(snapshot_memory));
    nd_byte_store_init(&legacy_store, legacy_memory, sizeof(legacy_memory));
    nd_pulse_snapshot_config_t snapshot_config = {
        .block = nd_block_ram_port(&snapshot_block),
        .offset = 0,
        .blob_bytes = sizeof(legacy_energy_record_t),
    };
    TEST_ASSERT_EQUAL_INT(0,
                          nd_pulse_snapshot_init(&snapshot, &snapshot_config));
    nd_arena_init(&arena, arena_memory, sizeof(arena_memory));
    config.meter_const = METER_CONST;
    config.cal_word = ND_CAL_ADD_POS;
    config.save_step = 30;
}

void tearDown(void) {}

static void test_empty_store_adopts_the_legacy_record_once(void)
{
    metering_state_t *state = new_state();
    legacy_energy_record_t record;

    seed_legacy(1u);
    TEST_ASSERT_EQUAL_INT(0, restore(state));
    TEST_ASSERT_EQUAL_UINT32(1u, forward_steps(state));
    TEST_ASSERT_EQUAL_INT(0, read_record(&record));
    TEST_ASSERT_TRUE(legacy_energy_valid(&record));
    TEST_ASSERT_EQUAL_UINT32(1u, record.active_p[1]);
    /* Generation 1 lands in slot 1, the alternate of generation & 1. */
    TEST_ASSERT_EQUAL_UINT32(1u, generation_of(1u));
}

static void test_blank_legacy_record_starts_at_zero(void)
{
    metering_state_t *state = new_state();
    legacy_energy_record_t record;

    TEST_ASSERT_EQUAL_INT(0, restore(state));
    TEST_ASSERT_EQUAL_UINT32(0u, forward_steps(state));
    TEST_ASSERT_EQUAL_INT(0, read_record(&record));
    TEST_ASSERT_TRUE(legacy_energy_valid(&record));
    TEST_ASSERT_EQUAL_UINT32(1u, generation_of(1u));
}

static void test_torn_store_is_a_fault_and_does_not_adopt_legacy(void)
{
    metering_state_t *state = new_state();
    metering_state_t *torn = new_state();

    seed_legacy(9u);
    add_steps(state, 1u);
    TEST_ASSERT_EQUAL_INT(0, commit(state)); /* generation 1, slot 1 */
    add_steps(state, 1u);
    TEST_ASSERT_EQUAL_INT(0, commit(state)); /* generation 2, slot 0 */
    snapshot_memory[0u * RECORD_BYTES + ND_PULSE_SNAPSHOT_HEADER_BYTES] ^= 1u;
    snapshot_memory[1u * RECORD_BYTES + ND_PULSE_SNAPSHOT_HEADER_BYTES] ^= 2u;
    reboot();

    TEST_ASSERT_EQUAL_INT(-1, restore(torn));
    TEST_ASSERT_EQUAL_UINT32(0u, forward_steps(torn));
}

static void test_commit_round_trips_and_advances_the_generation(void)
{
    metering_state_t *state = new_state();
    metering_state_t *restored = new_state();
    legacy_energy_record_t record;

    add_steps(state, 3u);
    TEST_ASSERT_EQUAL_INT(0, commit(state));
    TEST_ASSERT_EQUAL_UINT32(1u, generation_of(1u));
    TEST_ASSERT_EQUAL_INT(0, read_record(&record));
    TEST_ASSERT_EQUAL_UINT32(3u, record.active_p[1]);
    TEST_ASSERT_TRUE(legacy_energy_valid(&record));

    add_steps(state, 2u);
    TEST_ASSERT_EQUAL_INT(0, commit(state));
    TEST_ASSERT_EQUAL_UINT32(2u, generation_of(0u));
    TEST_ASSERT_EQUAL_INT(0, restore(restored));
    TEST_ASSERT_EQUAL_UINT32(5u, forward_steps(restored));
}

static void test_torn_newest_falls_back_to_the_previous_commit(void)
{
    metering_state_t *state = new_state();
    metering_state_t *restored = new_state();
    legacy_energy_record_t record;

    add_steps(state, 1u);
    TEST_ASSERT_EQUAL_INT(0, commit(state));
    TEST_ASSERT_EQUAL_UINT32(1u, generation_of(1u));
    add_steps(state, 1u);
    TEST_ASSERT_EQUAL_INT(0, commit(state));
    TEST_ASSERT_EQUAL_UINT32(2u, generation_of(0u));
    snapshot_memory[0u * RECORD_BYTES + ND_PULSE_SNAPSHOT_HEADER_BYTES] ^= 4u;
    reboot();

    TEST_ASSERT_EQUAL_INT(0, read_record(&record));
    TEST_ASSERT_TRUE(legacy_energy_valid(&record));
    TEST_ASSERT_EQUAL_UINT32(1u, record.active_p[1]);
    TEST_ASSERT_EQUAL_INT(0, restore(restored));
    TEST_ASSERT_EQUAL_UINT32(1u, forward_steps(restored));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_empty_store_adopts_the_legacy_record_once);
    RUN_TEST(test_blank_legacy_record_starts_at_zero);
    RUN_TEST(test_torn_store_is_a_fault_and_does_not_adopt_legacy);
    RUN_TEST(test_commit_round_trips_and_advances_the_generation);
    RUN_TEST(test_torn_newest_falls_back_to_the_previous_commit);
    return UNITY_END();
}
