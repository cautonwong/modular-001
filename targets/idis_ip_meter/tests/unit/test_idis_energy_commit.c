/* Purpose: a periodic save must not erase the 16 KiB journal when the energy
 * book has not changed. A counting block measures the erases a 300 s cadence
 * would cause; the book is compared with the committed base. */
#include "unity.h"

#include <stdint.h>
#include <string.h>

#include "domain/metering/pulse_lane.h"
#include "infra/memory/byte_store.h"
#include "infra/storage/block.h"
#include "infra/storage/pulse_store.h"
#include "targets/idis_ip_meter/cosem/nd_idis_energy_store.h"

#define JOURNAL_BYTES 16384u
#define BASE_BYTES 1024u
#define MEMORY_BYTES (JOURNAL_BYTES + 2u * BASE_BYTES)
#define LEGACY_BYTES 2048u
#define SAVES_PER_DAY (24u * 3600u / 300u)

typedef struct {
    nd_block_ops_t ops;
    uint8_t *data;
    uint32_t programs;
    uint32_t erase_calls;
    uint32_t erase_bytes;
} count_block_t;

static uint8_t memory[MEMORY_BYTES];
static uint8_t legacy_memory[LEGACY_BYTES];
static count_block_t block;
static nd_byte_store_t legacy;
static nd_pulse_store_storage_t storage;
static nd_pulse_store_t *store;
static nd_energy_set_t book;

static int count_read(void *ctx, uint32_t offset, uint8_t *buffer,
                      size_t length)
{
    count_block_t *counts = ctx;

    if (offset > counts->ops.size || length > counts->ops.size - offset) {
        return -1;
    }
    memcpy(buffer, counts->data + offset, length);
    return 0;
}

static int count_program(void *ctx, uint32_t offset, const uint8_t *buffer,
                         size_t length)
{
    count_block_t *counts = ctx;

    if (offset > counts->ops.size || length > counts->ops.size - offset) {
        return -1;
    }
    memcpy(counts->data + offset, buffer, length);
    counts->programs++;
    return 0;
}

static int count_erase(void *ctx, uint32_t offset, uint32_t length)
{
    count_block_t *counts = ctx;

    if (offset > counts->ops.size || length > counts->ops.size - offset) {
        return -1;
    }
    memset(counts->data + offset, 0xFF, length);
    counts->erase_calls++;
    counts->erase_bytes += length;
    return 0;
}

void setUp(void)
{
    memset(memory, 0xFF, sizeof(memory));
    memset(legacy_memory, 0x00, sizeof(legacy_memory));
    block = (count_block_t){
        .ops = {
            .ctx = &block,
            .read = count_read,
            .program = count_program,
            .erase = count_erase,
            .size = MEMORY_BYTES,
            .erase_unit = 4096u,
        },
        .data = memory,
    };
    nd_byte_store_init(&legacy, legacy_memory, sizeof(legacy_memory));
    nd_pulse_store_config_t config = {
        .block = &block.ops,
        .journal_offset = 0,
        .journal_bytes = JOURNAL_BYTES,
        .base_offset = {JOURNAL_BYTES, JOURNAL_BYTES + BASE_BYTES},
        .base_capacity = BASE_BYTES,
        .granularity = 1u,
    };
    TEST_ASSERT_EQUAL_INT(0, nd_pulse_store_init(&storage, &config));
    store = nd_pulse_store_port(&storage);
    nd_energy_set_init(&book, 2000u);
    /* First boot commits generation 1; count only the periodic saves. */
    TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_load(
                                 &book, store, nd_byte_store_port(&legacy), 0));
    block.programs = 0;
    block.erase_calls = 0;
    block.erase_bytes = 0;
}

void tearDown(void) {}

static void test_twenty_four_hours_of_saves_without_appends_do_not_erase(void)
{
    for (uint32_t save = 0; save < SAVES_PER_DAY; save++) {
        TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_save(
                                     &book, store, nd_byte_store_port(&legacy),
                                     0));
    }
    TEST_ASSERT_EQUAL_UINT32(0, block.erase_calls);
    TEST_ASSERT_EQUAL_UINT32(0, block.erase_bytes);
    TEST_ASSERT_EQUAL_UINT32(0, block.programs);
}

static void test_one_appended_pulse_commits_exactly_once(void)
{
    TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_pulse(
                                 &book, store, ND_ENERGY_FORWARD, 1u));
    TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_save(
                                 &book, store, nd_byte_store_port(&legacy), 0));
    TEST_ASSERT_EQUAL_UINT32(1, block.erase_calls);
    TEST_ASSERT_EQUAL_UINT32(JOURNAL_BYTES, block.erase_bytes);

    TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_save(
                                 &book, store, nd_byte_store_port(&legacy), 0));
    TEST_ASSERT_EQUAL_UINT32(1, block.erase_calls);

    nd_energy_set_t restored;
    nd_energy_set_init(&restored, 2000u);
    TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_load(
                                 &restored, store, nd_byte_store_port(&legacy),
                                 0));
    TEST_ASSERT_EQUAL_INT64(5, nd_energy_set_read_raw(
                                  &restored, ND_ENERGY_CHANNEL_ACTIVE_IMPORT,
                                  1));
}

static void test_register_clear_commits_at_the_next_save(void)
{
    TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_pulse(
                                 &book, store, ND_ENERGY_FORWARD, 1u));
    TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_save(
                                 &book, store, nd_byte_store_port(&legacy), 0));
    TEST_ASSERT_EQUAL_UINT32(1, block.erase_calls);

    nd_energy_set_reset(&book, ND_ENERGY_CHANNEL_ACTIVE_IMPORT);
    TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_save(
                                 &book, store, nd_byte_store_port(&legacy), 0));
    TEST_ASSERT_EQUAL_UINT32(2, block.erase_calls);
    TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_save(
                                 &book, store, nd_byte_store_port(&legacy), 0));
    TEST_ASSERT_EQUAL_UINT32(2, block.erase_calls);

    nd_energy_set_t restored;
    nd_energy_set_init(&restored, 2000u);
    TEST_ASSERT_EQUAL_INT(0, nd_idis_energy_load(
                                 &restored, store, nd_byte_store_port(&legacy),
                                 0));
    TEST_ASSERT_EQUAL_INT64(0, nd_energy_set_read_raw(
                                  &restored, ND_ENERGY_CHANNEL_ACTIVE_IMPORT,
                                  1));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_twenty_four_hours_of_saves_without_appends_do_not_erase);
    RUN_TEST(test_one_appended_pulse_commits_exactly_once);
    RUN_TEST(test_register_clear_commits_at_the_next_save);
    return UNITY_END();
}
