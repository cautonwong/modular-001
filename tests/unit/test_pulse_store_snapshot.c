/* Purpose: make the fallback's risk explicit. The snapshot binding keeps the
 * legacy whole-record rewrite: append persists nothing and commit rewrites
 * everything, so a power loss loses every pulse since the previous commit.
 * With the current 200-pulse save cadence the bound is 199 pulses, while the
 * journal recovers the same run with no loss. */
#include "unity.h"

#include <stdint.h>
#include <string.h>

#include "domain/metering/pulse_lane.h"
#include "infra/storage/block_memory.h"
#include "infra/storage/pulse_snapshot.h"
#include "infra/storage/pulse_store.h"
#include "support/pulse_harness.h"

#define SNAPSHOT_MEMORY 2048u
#define JOURNAL_BYTES 16384u
#define BASE_BYTES 1024u
#define JOURNAL_MEMORY (JOURNAL_BYTES + 2u * BASE_BYTES)
#define SAVE_PULSES 200u
#define TRUE_PULSES 399u

static uint8_t snapshot_memory[SNAPSHOT_MEMORY];
static uint8_t journal_memory[JOURNAL_MEMORY];
static nd_block_ram_t snapshot_block;
static nd_block_ram_t journal_block;
static nd_pulse_snapshot_storage_t snapshot;
static nd_pulse_store_storage_t journal;

static nd_pulse_snapshot_config_t snapshot_config(void)
{
    nd_pulse_snapshot_config_t config = {
        .block = nd_block_ram_port(&snapshot_block),
        .offset = 0,
        .blob_bytes = sizeof(nd_energy_set_t),
    };

    return config;
}

static nd_pulse_store_config_t journal_config(void)
{
    nd_pulse_store_config_t config = {
        .block = nd_block_ram_port(&journal_block),
        .journal_offset = 0,
        .journal_bytes = JOURNAL_BYTES,
        .base_offset = {JOURNAL_BYTES, JOURNAL_BYTES + BASE_BYTES},
        .base_capacity = BASE_BYTES,
        .granularity = ND_PULSE_PROGRAM_GRANULARITY,
    };

    return config;
}

static void start_snapshot(void)
{
    nd_pulse_snapshot_config_t config;

    memset(snapshot_memory, 0xFF, sizeof(snapshot_memory));
    nd_block_ram_init(&snapshot_block, snapshot_memory, sizeof(snapshot_memory));
    config = snapshot_config();
    TEST_ASSERT_EQUAL_INT(0, nd_pulse_snapshot_init(&snapshot, &config));
}

static void start_journal(void)
{
    nd_pulse_store_config_t config;

    memset(journal_memory, 0xFF, sizeof(journal_memory));
    nd_block_ram_init(&journal_block, journal_memory, sizeof(journal_memory));
    config = journal_config();
    TEST_ASSERT_EQUAL_INT(0, nd_pulse_store_init(&journal, &config));
}

static void reboot_snapshot(void)
{
    nd_pulse_snapshot_config_t config = snapshot_config();

    TEST_ASSERT_EQUAL_INT(0, nd_pulse_snapshot_init(&snapshot, &config));
}

static void reboot_journal(void)
{
    nd_pulse_store_config_t config = journal_config();

    TEST_ASSERT_EQUAL_INT(0, nd_pulse_store_init(&journal, &config));
}

static void commit_snapshot(const nd_energy_set_t *set)
{
    TEST_ASSERT_EQUAL_INT(
        ND_PULSE_OK,
        nd_pulse_store_commit(nd_pulse_snapshot_port(&snapshot),
                              (const uint8_t *)set, sizeof(*set)));
}

static void commit_journal(const nd_energy_set_t *set)
{
    TEST_ASSERT_EQUAL_INT(
        ND_PULSE_OK,
        nd_pulse_store_commit(nd_pulse_store_port(&journal),
                              (const uint8_t *)set, sizeof(*set)));
}

static void pulse_both(nd_energy_set_t *set)
{
    TEST_ASSERT_EQUAL_INT(
        ND_PULSE_OK,
        nd_pulse_store_append(nd_pulse_snapshot_port(&snapshot),
                              nd_energy_pulse_lane(ND_ENERGY_FORWARD, 1)));
    TEST_ASSERT_EQUAL_INT(
        ND_PULSE_OK,
        nd_pulse_store_append(nd_pulse_store_port(&journal),
                              nd_energy_pulse_lane(ND_ENERGY_FORWARD, 1)));
    pulse_add(set, ND_ENERGY_FORWARD, 1);
}

void setUp(void)
{
    start_snapshot();
    start_journal();
}

void tearDown(void) {}

static void test_snapshot_blank_and_capacity(void)
{
    uint8_t buffer[sizeof(nd_energy_set_t)];
    size_t length = 0;
    nd_energy_set_t set;

    TEST_ASSERT_EQUAL_INT(
        ND_PULSE_EMPTY,
        nd_pulse_store_base(nd_pulse_snapshot_port(&snapshot), buffer,
                            sizeof(buffer), &length));
    pulse_set_init(&set);
    commit_snapshot(&set);
    TEST_ASSERT_EQUAL_INT(
        ND_PULSE_FULL,
        nd_pulse_store_base(nd_pulse_snapshot_port(&snapshot), buffer,
                            sizeof(buffer) - 1u, &length));
    TEST_ASSERT_EQUAL_UINT(sizeof(nd_energy_set_t), length);
}

static void test_snapshot_loses_the_199_pulse_window(void)
{
    nd_energy_set_t set;
    nd_energy_set_t recovered;

    pulse_set_init(&set);
    commit_snapshot(&set);
    commit_journal(&set);
    for (uint32_t index = 1; index <= TRUE_PULSES; index++) {
        pulse_both(&set);
        if (index % SAVE_PULSES == 0u) {
            commit_snapshot(&set);
            commit_journal(&set);
        }
    }
    reboot_snapshot();
    TEST_ASSERT_EQUAL_INT(
        0, pulse_recover(nd_pulse_snapshot_port(&snapshot), &recovered));
    TEST_ASSERT_EQUAL_UINT32(SAVE_PULSES, pulse_total(&recovered));
    TEST_ASSERT_EQUAL_UINT32(199,
                             TRUE_PULSES - pulse_total(&recovered));
    commit_snapshot(&set);
    reboot_snapshot();
    TEST_ASSERT_EQUAL_INT(
        0, pulse_recover(nd_pulse_snapshot_port(&snapshot), &recovered));
    TEST_ASSERT_EQUAL_UINT32(TRUE_PULSES, pulse_total(&recovered));
}

static void test_journal_recovers_the_same_run(void)
{
    nd_energy_set_t set;
    nd_energy_set_t recovered;

    pulse_set_init(&set);
    commit_snapshot(&set);
    commit_journal(&set);
    for (uint32_t index = 1; index <= TRUE_PULSES; index++) {
        pulse_both(&set);
        if (index % SAVE_PULSES == 0u) {
            commit_snapshot(&set);
            commit_journal(&set);
        }
    }
    reboot_journal();
    TEST_ASSERT_EQUAL_INT(
        0, pulse_recover(nd_pulse_store_port(&journal), &recovered));
    TEST_ASSERT_EQUAL_UINT32(TRUE_PULSES, pulse_total(&recovered));
}

static void test_the_two_bindings_differ_by_the_window(void)
{
    nd_energy_set_t set;
    nd_energy_set_t snapshot_set;
    nd_energy_set_t journal_set;

    pulse_set_init(&set);
    commit_snapshot(&set);
    commit_journal(&set);
    for (uint32_t index = 1; index <= TRUE_PULSES; index++) {
        pulse_both(&set);
        if (index % SAVE_PULSES == 0u) {
            commit_snapshot(&set);
            commit_journal(&set);
        }
    }
    reboot_snapshot();
    reboot_journal();
    TEST_ASSERT_EQUAL_INT(
        0, pulse_recover(nd_pulse_snapshot_port(&snapshot), &snapshot_set));
    TEST_ASSERT_EQUAL_INT(
        0, pulse_recover(nd_pulse_store_port(&journal), &journal_set));
    TEST_ASSERT_EQUAL_UINT32(TRUE_PULSES - SAVE_PULSES,
                             pulse_total(&journal_set)
                                 - pulse_total(&snapshot_set));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_snapshot_blank_and_capacity);
    RUN_TEST(test_snapshot_loses_the_199_pulse_window);
    RUN_TEST(test_journal_recovers_the_same_run);
    RUN_TEST(test_the_two_bindings_differ_by_the_window);
    return UNITY_END();
}
