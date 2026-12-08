#include "unity.h"

#include "components/services/metering/demand_registry.h"

typedef struct {
    uint32_t oad;
    nd_demand_update_t update;
    uint32_t value;
    uint32_t fee_value;
} update_record_t;

typedef struct {
    update_record_t records[4];
    uint8_t count;
} update_log_t;

void setUp(void) {}
void tearDown(void) {}

static void on_update(void *ctx, uint32_t oad, nd_demand_update_t update,
                      uint32_t value, uint32_t fee_value)
{
    update_log_t *log = ctx;
    update_record_t *record = &log->records[log->count++];

    record->oad = oad;
    record->update = update;
    record->value = value;
    record->fee_value = fee_value;
}

static nd_demand_registry_t *init_registry(
    nd_demand_registry_storage_t *registry_storage,
    nd_demand_entry_config_t *entries, uint8_t count)
{
    static nd_demand_storage_t demand_storage[2];
    static uint32_t slides[2][3];

    for (uint8_t index = 0; index < count; index++) {
        entries[index].config.slide = slides[index];
    }
    nd_demand_registry_config_t config = {
        .entries = entries,
        .demand_storage = demand_storage,
        .count = count,
    };
    return nd_demand_registry_init(registry_storage, &config);
}

static void accumulate_seconds(nd_demand_registry_t *registry, uint8_t minutes)
{
    for (uint8_t minute = 0; minute < minutes; minute++) {
        for (uint8_t second = 0; second < 60; second++) {
            nd_demand_registry_on_second(registry);
        }
    }
}

static void test_registry_reports_each_entry_with_its_oad(void)
{
    int32_t forward_power = 100;
    int32_t reverse_power = -60;
    nd_demand_entry_config_t entries[2] = {
        {&forward_power, 0x20210200, {3, 1, 3, 0, NULL}},
        {&reverse_power, 0x20210201, {3, 1, 3, 0, NULL}},
    };
    nd_demand_registry_storage_t storage;
    nd_demand_registry_t *registry =
        init_registry(&storage, entries, 2);
    TEST_ASSERT_NOT_NULL(registry);

    accumulate_seconds(registry, 1);
    update_log_t log = {0};
    nd_demand_registry_on_minute(registry, on_update, &log);

    TEST_ASSERT_EQUAL_UINT8(2, log.count);
    TEST_ASSERT_EQUAL_UINT32(0x20210200, log.records[0].oad);
    TEST_ASSERT_EQUAL_UINT32(33, log.records[0].value);
    TEST_ASSERT_EQUAL_UINT32(0x20210201, log.records[1].oad);
    TEST_ASSERT_EQUAL_UINT32(20, log.records[1].value);
}

static void test_mode_one_entry_waits_for_the_full_window(void)
{
    int32_t power = 100;
    nd_demand_config_t config = {3, 1, 3, 1, NULL};
    nd_demand_entry_config_t entry = {&power, 0x20210200, config};
    nd_demand_registry_storage_t storage;
    nd_demand_registry_t *registry = init_registry(&storage, &entry, 1);
    TEST_ASSERT_NOT_NULL(registry);

    update_log_t log = {0};
    accumulate_seconds(registry, 1);
    nd_demand_registry_on_minute(registry, on_update, &log);
    TEST_ASSERT_EQUAL_UINT8(0, log.count);

    accumulate_seconds(registry, 2);
    nd_demand_registry_on_minute(registry, on_update, &log);
    TEST_ASSERT_EQUAL_UINT8(0, log.count);

    accumulate_seconds(registry, 1);
    nd_demand_registry_on_minute(registry, on_update, &log);
    TEST_ASSERT_EQUAL_UINT8(1, log.count);
    TEST_ASSERT_EQUAL_UINT32(100, log.records[0].value);
}

static void test_registry_uses_caller_storage(void)
{
    int32_t power = 100;
    nd_demand_entry_config_t entry = {&power, 0x20210200, {3, 1, 3, 0, NULL}};
    nd_demand_registry_storage_t storage;

    nd_demand_registry_t *registry = init_registry(&storage, &entry, 1);
    TEST_ASSERT_NOT_NULL(registry);
    TEST_ASSERT_EQUAL_PTR(nd_demand_registry_of(&storage), registry);
}

static void test_registry_reset_drops_the_window(void)
{
    int32_t power = 100;
    nd_demand_entry_config_t entry = {&power, 0x20210200, {3, 1, 3, 0, NULL}};
    nd_demand_registry_storage_t storage;
    nd_demand_registry_t *registry = init_registry(&storage, &entry, 1);
    TEST_ASSERT_NOT_NULL(registry);

    accumulate_seconds(registry, 1);
    update_log_t first = {0};
    nd_demand_registry_on_minute(registry, on_update, &first);
    TEST_ASSERT_EQUAL_UINT32(33, first.records[0].value);

    nd_demand_registry_reset(registry);
    accumulate_seconds(registry, 1);
    update_log_t second = {0};
    nd_demand_registry_on_minute(registry, on_update, &second);
    TEST_ASSERT_EQUAL_UINT8(1, second.count);
    TEST_ASSERT_EQUAL_UINT32(33, second.records[0].value);
}

static void test_registry_rejects_invalid_arguments(void)
{
    int32_t power = 100;
    nd_demand_entry_config_t entry = {&power, 0, {3, 1, 3, 0, NULL}};
    nd_demand_registry_storage_t storage;
    nd_demand_storage_t demand_storage[1];
    uint32_t slide[3];
    entry.config.slide = slide;
    nd_demand_registry_config_t config = {&entry, demand_storage, 1};

    TEST_ASSERT_NULL(nd_demand_registry_init(NULL, &config));
    TEST_ASSERT_NULL(nd_demand_registry_init(&storage, NULL));
    config.count = 0;
    TEST_ASSERT_NULL(nd_demand_registry_init(&storage, &config));
    config.count = 1;
    config.entries = NULL;
    TEST_ASSERT_NULL(nd_demand_registry_init(&storage, &config));
    config.entries = &entry;
    config.demand_storage = NULL;
    TEST_ASSERT_NULL(nd_demand_registry_init(&storage, &config));

    entry.config.slide = NULL;
    config.demand_storage = demand_storage;
    TEST_ASSERT_NULL(nd_demand_registry_init(&storage, &config));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_registry_reports_each_entry_with_its_oad);
    RUN_TEST(test_mode_one_entry_waits_for_the_full_window);
    RUN_TEST(test_registry_uses_caller_storage);
    RUN_TEST(test_registry_reset_drops_the_window);
    RUN_TEST(test_registry_rejects_invalid_arguments);
    return UNITY_END();
}
