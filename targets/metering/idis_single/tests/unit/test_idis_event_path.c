#include "unity.h"

#include <string.h>
#include "components/storage/memory/byte_store.h"

#include "components/storage/memory/byte_store.h"

#include "components/profiles/idis_pack3/cosem/nd_cosem_classes.h"
#include "components/profiles/idis_pack3/cosem/nd_cosem_port.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_event_map.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_objects.h"
#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"
#include "components/profiles/idis_pack3/mapper_idis/generated/nd_idis_obis_table.h"

typedef enum {
    ND_DATA_KIND_SECURITY_FC = 1,
    ND_DATA_KIND_FIRMWARE_ID = 2,
    ND_DATA_KIND_FIRMWARE_SIG = 3,
    ND_DATA_KIND_PROFILE_STATUS = 4,
    ND_DATA_KIND_EVENT_OBJECT = 5,
    ND_DATA_KIND_ALARM_REG_1 = 6,
    ND_DATA_KIND_EVENT_COUNTER = 7,
    ND_DATA_KIND_U32_SLOT = 8,
    ND_DATA_KIND_POWER_FAIL_COUNT = 9,
    ND_DATA_KIND_LOCAL_CLOCK = 10,
    ND_DATA_KIND_CONSUMER = 11,
    ND_DATA_KIND_LDN = 12,
    ND_DATA_KIND_DEVICE_ID = 13,
    ND_DATA_KIND_MBUS_DEVICE_ID = 14,
    ND_DATA_KIND_ACTIVE_TARIFF = 15,
} nd_data_kind_t;

#define ND_DATA_FLAG_WRITABLE 0x01u
#define ND_DATA_FLAG_CAPTURE_U32 0x02u

typedef struct {
    nd_obis_t ln;
    uint8_t kind;
    uint8_t index;
    uint8_t flags;
    uint8_t aux;
} nd_data_row_t;

#include "nd_ic_data_table.inc"

static const nd_obis_t k_frozen_data_profile_targets[] = {
    { 1, 0, 99, 1, 0, 255 },
    { 1, 0, 99, 2, 0, 255 },
    { 1, 0, 99, 14, 0, 255 },
    { 0, 1, 24, 3, 0, 255 },
    { 0, 2, 24, 3, 0, 255 },
    { 0, 3, 24, 3, 0, 255 },
    { 0, 4, 24, 3, 0, 255 },
};

static const nd_data_row_t k_frozen_data_rows[] = {
    { .ln = { 0, 0, 42, 0, 0, 255 }, .kind = ND_DATA_KIND_LDN, .index = 0u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 43, 1, 0, 255 }, .kind = ND_DATA_KIND_SECURITY_FC, .index = 0u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 43, 1, 1, 255 }, .kind = ND_DATA_KIND_SECURITY_FC, .index = 1u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 1, 0, 255 }, .kind = ND_DATA_KIND_DEVICE_ID, .index = 0u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 1, 1, 255 }, .kind = ND_DATA_KIND_DEVICE_ID, .index = 1u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 1, 2, 255 }, .kind = ND_DATA_KIND_DEVICE_ID, .index = 2u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 1, 3, 255 }, .kind = ND_DATA_KIND_DEVICE_ID, .index = 3u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 1, 4, 255 }, .kind = ND_DATA_KIND_DEVICE_ID, .index = 4u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 1, 5, 255 }, .kind = ND_DATA_KIND_DEVICE_ID, .index = 5u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 7, 9, 255 }, .kind = ND_DATA_KIND_POWER_FAIL_COUNT, .index = 1u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 7, 21, 255 }, .kind = ND_DATA_KIND_POWER_FAIL_COUNT, .index = 0u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 10, 1, 255 }, .kind = ND_DATA_KIND_PROFILE_STATUS, .index = 0u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 10, 2, 255 }, .kind = ND_DATA_KIND_PROFILE_STATUS, .index = 1u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 10, 4, 255 }, .kind = ND_DATA_KIND_PROFILE_STATUS, .index = 2u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 11, 0, 255 }, .kind = ND_DATA_KIND_EVENT_OBJECT, .index = 0u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 11, 1, 255 }, .kind = ND_DATA_KIND_EVENT_OBJECT, .index = 1u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 11, 2, 255 }, .kind = ND_DATA_KIND_EVENT_OBJECT, .index = 2u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 11, 3, 255 }, .kind = ND_DATA_KIND_EVENT_OBJECT, .index = 3u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 11, 4, 255 }, .kind = ND_DATA_KIND_EVENT_OBJECT, .index = 4u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 11, 5, 255 }, .kind = ND_DATA_KIND_EVENT_OBJECT, .index = 5u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 11, 6, 255 }, .kind = ND_DATA_KIND_EVENT_OBJECT, .index = 5u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 13, 0, 255 }, .kind = ND_DATA_KIND_CONSUMER, .index = 0u, .flags = (ND_DATA_FLAG_WRITABLE), .aux = 0u },
    { .ln = { 0, 0, 96, 13, 1, 255 }, .kind = ND_DATA_KIND_CONSUMER, .index = 1u, .flags = (ND_DATA_FLAG_WRITABLE), .aux = 0u },
    { .ln = { 0, 0, 96, 14, 0, 255 }, .kind = ND_DATA_KIND_ACTIVE_TARIFF, .index = 0u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 15, 0, 255 }, .kind = ND_DATA_KIND_EVENT_COUNTER, .index = 0u, .flags = (ND_DATA_FLAG_CAPTURE_U32), .aux = 0u },
    { .ln = { 0, 0, 96, 15, 1, 255 }, .kind = ND_DATA_KIND_EVENT_COUNTER, .index = 1u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 15, 2, 255 }, .kind = ND_DATA_KIND_EVENT_COUNTER, .index = 2u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 15, 3, 255 }, .kind = ND_DATA_KIND_EVENT_COUNTER, .index = 3u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 15, 4, 255 }, .kind = ND_DATA_KIND_EVENT_COUNTER, .index = 4u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 15, 5, 255 }, .kind = ND_DATA_KIND_EVENT_COUNTER, .index = 5u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 15, 6, 255 }, .kind = ND_DATA_KIND_EVENT_COUNTER, .index = 6u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 15, 7, 255 }, .kind = ND_DATA_KIND_EVENT_COUNTER, .index = 7u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 15, 8, 255 }, .kind = ND_DATA_KIND_EVENT_COUNTER, .index = 8u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 15, 9, 255 }, .kind = ND_DATA_KIND_EVENT_COUNTER, .index = 9u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 15, 10, 255 }, .kind = ND_DATA_KIND_EVENT_COUNTER, .index = 10u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 96, 15, 11, 255 }, .kind = ND_DATA_KIND_EVENT_COUNTER, .index = 11u, .flags = 0, .aux = 0u },
    { .ln = { 0, 0, 97, 97, 0, 255 }, .kind = ND_DATA_KIND_U32_SLOT, .index = 5u, .flags = (ND_DATA_FLAG_WRITABLE), .aux = 0u },
    { .ln = { 0, 0, 97, 98, 0, 255 }, .kind = ND_DATA_KIND_ALARM_REG_1, .index = 0u, .flags = (ND_DATA_FLAG_CAPTURE_U32), .aux = 0u },
    { .ln = { 0, 0, 97, 98, 1, 255 }, .kind = ND_DATA_KIND_U32_SLOT, .index = 0u, .flags = (ND_DATA_FLAG_WRITABLE), .aux = 0u },
    { .ln = { 0, 0, 97, 98, 10, 255 }, .kind = ND_DATA_KIND_U32_SLOT, .index = 1u, .flags = (ND_DATA_FLAG_WRITABLE), .aux = 0u },
    { .ln = { 0, 0, 97, 98, 11, 255 }, .kind = ND_DATA_KIND_U32_SLOT, .index = 2u, .flags = (ND_DATA_FLAG_WRITABLE), .aux = 0u },
    { .ln = { 0, 0, 97, 98, 20, 255 }, .kind = ND_DATA_KIND_U32_SLOT, .index = 3u, .flags = (ND_DATA_FLAG_WRITABLE), .aux = 0u },
    { .ln = { 0, 0, 97, 98, 21, 255 }, .kind = ND_DATA_KIND_U32_SLOT, .index = 4u, .flags = (ND_DATA_FLAG_WRITABLE), .aux = 0u },
    { .ln = { 0, 1, 96, 1, 0, 255 }, .kind = ND_DATA_KIND_MBUS_DEVICE_ID, .index = 0u, .flags = (ND_DATA_FLAG_WRITABLE), .aux = 0u },
    { .ln = { 0, 1, 96, 1, 1, 255 }, .kind = ND_DATA_KIND_MBUS_DEVICE_ID, .index = 0u, .flags = (ND_DATA_FLAG_WRITABLE), .aux = 1u },
    { .ln = { 0, 1, 96, 10, 3, 255 }, .kind = ND_DATA_KIND_PROFILE_STATUS, .index = 3u, .flags = 0, .aux = 0u },
    { .ln = { 0, 1, 96, 11, 4, 255 }, .kind = ND_DATA_KIND_EVENT_OBJECT, .index = 3u, .flags = 0, .aux = 0u },
    { .ln = { 0, 2, 96, 1, 0, 255 }, .kind = ND_DATA_KIND_MBUS_DEVICE_ID, .index = 1u, .flags = (ND_DATA_FLAG_WRITABLE), .aux = 0u },
    { .ln = { 0, 2, 96, 1, 1, 255 }, .kind = ND_DATA_KIND_MBUS_DEVICE_ID, .index = 1u, .flags = (ND_DATA_FLAG_WRITABLE), .aux = 1u },
    { .ln = { 0, 2, 96, 10, 3, 255 }, .kind = ND_DATA_KIND_PROFILE_STATUS, .index = 4u, .flags = 0, .aux = 0u },
    { .ln = { 0, 2, 96, 11, 4, 255 }, .kind = ND_DATA_KIND_EVENT_OBJECT, .index = 3u, .flags = 0, .aux = 0u },
    { .ln = { 0, 3, 96, 1, 0, 255 }, .kind = ND_DATA_KIND_MBUS_DEVICE_ID, .index = 2u, .flags = (ND_DATA_FLAG_WRITABLE), .aux = 0u },
    { .ln = { 0, 3, 96, 1, 1, 255 }, .kind = ND_DATA_KIND_MBUS_DEVICE_ID, .index = 2u, .flags = (ND_DATA_FLAG_WRITABLE), .aux = 1u },
    { .ln = { 0, 3, 96, 10, 3, 255 }, .kind = ND_DATA_KIND_PROFILE_STATUS, .index = 5u, .flags = 0, .aux = 0u },
    { .ln = { 0, 3, 96, 11, 4, 255 }, .kind = ND_DATA_KIND_EVENT_OBJECT, .index = 3u, .flags = 0, .aux = 0u },
    { .ln = { 0, 4, 96, 1, 0, 255 }, .kind = ND_DATA_KIND_MBUS_DEVICE_ID, .index = 3u, .flags = (ND_DATA_FLAG_WRITABLE), .aux = 0u },
    { .ln = { 0, 4, 96, 1, 1, 255 }, .kind = ND_DATA_KIND_MBUS_DEVICE_ID, .index = 3u, .flags = (ND_DATA_FLAG_WRITABLE), .aux = 1u },
    { .ln = { 0, 4, 96, 10, 3, 255 }, .kind = ND_DATA_KIND_PROFILE_STATUS, .index = 6u, .flags = 0, .aux = 0u },
    { .ln = { 0, 4, 96, 11, 4, 255 }, .kind = ND_DATA_KIND_EVENT_OBJECT, .index = 3u, .flags = 0, .aux = 0u },
    { .ln = { 1, 0, 0, 2, 0, 255 }, .kind = ND_DATA_KIND_FIRMWARE_ID, .index = 0u, .flags = 0, .aux = 0u },
    { .ln = { 1, 0, 0, 2, 8, 255 }, .kind = ND_DATA_KIND_FIRMWARE_SIG, .index = 0u, .flags = 0, .aux = 0u },
    { .ln = { 1, 0, 0, 9, 1, 255 }, .kind = ND_DATA_KIND_LOCAL_CLOCK, .index = 0u, .flags = 0, .aux = 0u },
    { .ln = { 1, 0, 0, 9, 2, 255 }, .kind = ND_DATA_KIND_LOCAL_CLOCK, .index = 1u, .flags = 0, .aux = 0u },
    { .ln = { 1, 0, 96, 10, 1, 255 }, .kind = ND_DATA_KIND_PROFILE_STATUS, .index = 2u, .flags = 0, .aux = 0u },
    { .ln = { 1, 1, 0, 2, 0, 255 }, .kind = ND_DATA_KIND_FIRMWARE_ID, .index = 1u, .flags = 0, .aux = 0u },
    { .ln = { 1, 1, 0, 2, 8, 255 }, .kind = ND_DATA_KIND_FIRMWARE_SIG, .index = 1u, .flags = 0, .aux = 0u },
    { .ln = { 1, 2, 0, 2, 0, 255 }, .kind = ND_DATA_KIND_FIRMWARE_ID, .index = 2u, .flags = 0, .aux = 0u },
    { .ln = { 1, 2, 0, 2, 8, 255 }, .kind = ND_DATA_KIND_FIRMWARE_SIG, .index = 2u, .flags = 0, .aux = 0u },
};

void setUp(void) {}
void tearDown(void) {}

static int fake_clock_read(void *ctx, nd_dlms_datetime_t *now)
{
    (void)ctx;
    *now = (nd_dlms_datetime_t){
        .year = 2026,
        .month = 11,
        .day = 11,
        .hour = 12,
        .minute = 0,
        .second = 0,
    };
    return 0;
}

static void test_event_log_uses_profile_store(void)
{
    static uint8_t memory[2048];
    nd_byte_store_t store;
    nd_byte_store_init(&store, memory, sizeof(memory));

    nd_clock_port_t clock_port = {.ctx = NULL, .read = fake_clock_read};
    const nd_capture_object_t captures[] = {
        {ND_IC_CLOCK, ND_OBIS_CLOCK, 2, 0},
        {ND_IC_DATA, ND_OBIS_EVENT_OBJECT_STANDARD, 2, 0},
    };
    nd_idis_objects_t objects = {0};
    objects.clock.port = &clock_port;
    nd_idis_event_init(&objects.event, nd_idis_event_rules,
                       nd_idis_event_rule_count);
    nd_idis_profile_config_t config = {
        .ln = ND_OBIS_STANDARD_EVENT_LOG,
        .store = nd_byte_store_port(&store),
        .base_offset = 0,
        .capacity = 4,
        .slot_size = 128,
        .clock = &clock_port,
        .capture_count = 2,
        .capture_period = 0,
    };
    config.captures[0] = captures[0];
    config.captures[1] = captures[1];
    TEST_ASSERT_EQUAL_INT(0, nd_idis_profiles_init(&objects.profiles, &config, 1, 0, NULL));
    void *port = &objects;
    nd_idis_profiles_bind_port(&objects.profiles, port);
    nd_idis_event_bind_log(
        &objects.event,
        nd_idis_profiles_find(&objects.profiles, &ND_OBIS_STANDARD_EVENT_LOG),
        port, &clock_port, 16);
    nd_idis_event_bind_profiles(&objects.event, &objects.profiles);

    TEST_ASSERT_EQUAL_INT(0, nd_idis_event_raise(&objects.event, 1));
    TEST_ASSERT_TRUE(nd_profile_status_has(objects.profiles.items[0].status,
                                           ND_PROFILE_STATUS_PDN));
    TEST_ASSERT_EQUAL_INT(0, nd_idis_event_raise(&objects.event, 68));
    TEST_ASSERT_EQUAL_UINT16(
        2, nd_event_log_count(nd_event_log_of(&objects.event.log)));
    TEST_ASSERT_EQUAL_UINT16(
        2, nd_profile_store_entries(
               objects.profiles.items[0].store));
}

static void test_event_raise_updates_object_alarm_and_counter(void)
{
    nd_idis_objects_t objects = {0};
    nd_idis_event_init(&objects.event, nd_idis_event_rules,
                       nd_idis_event_rule_count);

    TEST_ASSERT_EQUAL_INT(0, nd_idis_event_raise(&objects.event, 7));
    TEST_ASSERT_EQUAL_INT(0, nd_idis_event_raise(&objects.event, 100));
    TEST_ASSERT_EQUAL_INT(0, nd_idis_event_raise(&objects.event, 1));
    TEST_ASSERT_TRUE(nd_profile_status_has(objects.event.profile_status,
                                           ND_PROFILE_STATUS_PDN));
    TEST_ASSERT_EQUAL_INT(0, nd_idis_event_raise(&objects.event, 68));
    TEST_ASSERT_EQUAL_UINT16(
        4, nd_event_log_count(nd_event_log_of(&objects.event.log)));

    uint8_t buffer[16] = {0};
    nd_axdr_writer_t out;

    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_DATA,
                                            &ND_OBIS_EVENT_OBJECT_STANDARD, 2,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT8(0x11, buffer[0]);
    TEST_ASSERT_EQUAL_UINT8(68, buffer[1]);

    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_DATA,
                                            &ND_OBIS_ALARM_REGISTER_1, 2, NULL,
                                            &out));
    TEST_ASSERT_EQUAL_UINT8(0x06, buffer[0]);
    TEST_ASSERT_EQUAL_UINT32((1u << 1) | (1u << 16),
                             ((uint32_t)buffer[1] << 24)
                                 | ((uint32_t)buffer[2] << 16)
                                 | ((uint32_t)buffer[3] << 8) | buffer[4]);

    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_DATA,
                                            &ND_OBIS_EVENT_COUNTER_1, 2, NULL,
                                            &out));
    TEST_ASSERT_EQUAL_UINT8(0x06, buffer[0]);
    TEST_ASSERT_EQUAL_UINT32(4, ((uint32_t)buffer[1] << 24)
                                    | ((uint32_t)buffer[2] << 16)
                                    | ((uint32_t)buffer[3] << 8) | buffer[4]);
}


static void test_event_state_persists_log_and_status(void)
{
    static uint8_t memory[1024];
    nd_byte_store_t store;
    nd_byte_store_init(&store, memory, sizeof(memory));
    nd_idis_objects_t objects = {0};
    nd_idis_event_init(&objects.event, nd_idis_event_rules,
                       nd_idis_event_rule_count);
    TEST_ASSERT_EQUAL_INT(0, nd_idis_event_raise(&objects.event, 1));
    TEST_ASSERT_EQUAL_INT(0, nd_idis_event_raise(&objects.event, 7));
    TEST_ASSERT_EQUAL_INT(0, nd_idis_event_save(&objects.event,
                                                nd_byte_store_port(&store), 0));

    nd_idis_objects_t restored = {0};
    nd_idis_event_init(&restored.event, nd_idis_event_rules,
                       nd_idis_event_rule_count);
    TEST_ASSERT_EQUAL_INT(0, nd_idis_event_load(&restored.event,
                                                nd_byte_store_port(&store), 0));
    TEST_ASSERT_EQUAL_UINT8(7, restored.event.latest_event_code);
    TEST_ASSERT_EQUAL_UINT16(
        2, nd_event_log_count(nd_event_log_of(&restored.event.log)));
    TEST_ASSERT_EQUAL_UINT32(2, restored.event.counters[0]);
    TEST_ASSERT_TRUE(nd_profile_status_has(restored.event.profile_status,
                                           ND_PROFILE_STATUS_PDN));
}


static void test_event_save_matches_persisted_record(void)
{
    static uint8_t memory[1024];
    nd_byte_store_t store;
    nd_byte_store_init(&store, memory, sizeof(memory));
    nd_idis_objects_t objects = {0};
    nd_idis_event_init(&objects.event, nd_idis_event_rules,
                       nd_idis_event_rule_count);
    TEST_ASSERT_EQUAL_INT(0, nd_idis_event_raise(&objects.event, 1));
    TEST_ASSERT_EQUAL_INT(0, nd_idis_event_raise(&objects.event, 7));
    TEST_ASSERT_EQUAL_INT(0, nd_idis_event_raise(&objects.event, 26));
    TEST_ASSERT_EQUAL_INT(0, nd_idis_event_save(&objects.event,
                                                nd_byte_store_port(&store), 0));

    nd_idis_event_record_t expected;
    memset(&expected, 0, sizeof(expected));
    expected.magic = ND_IDIS_EVENT_MAGIC;
    expected.latest_event_code = objects.event.latest_event_code;
    expected.profile_status = objects.event.profile_status;
    const nd_event_log_t *log = nd_event_log_of(&objects.event.log);
    expected.log_count = (uint8_t)nd_event_log_count(log);
    expected.log_head = (uint8_t)nd_event_log_head(log);
    nd_event_log_export(log, expected.log);
    memcpy(expected.log_codes, objects.event.log_codes,
           sizeof(expected.log_codes));
    memcpy(expected.counters, objects.event.counters,
           sizeof(expected.counters));
    memcpy(expected.registers, objects.event.alarm.registers,
           sizeof(expected.registers));
    memcpy(expected.filters, objects.event.alarm.filters,
           sizeof(expected.filters));
    memcpy(expected.descriptors, objects.event.descriptors,
           sizeof(expected.descriptors));
    expected.error_register = objects.event.error_register;

    TEST_ASSERT_EQUAL_UINT32(500u, (uint32_t)sizeof(expected));
    TEST_ASSERT_EQUAL_MEMORY(&expected, memory, sizeof(expected));
}


static void test_event_raise_ex_keeps_business_fields(void)
{
    nd_idis_objects_t objects = {0};
    nd_idis_event_init(&objects.event, nd_idis_event_rules,
                       nd_idis_event_rule_count);
    TEST_ASSERT_EQUAL_INT(0, nd_idis_event_raise_ex(&objects.event, 1, 2, 3,
                                                    120, -45));
    const nd_event_record_t *record =
        nd_event_log_latest(nd_event_log_of(&objects.event.log));
    TEST_ASSERT_NOT_NULL(record);
    TEST_ASSERT_EQUAL_UINT8(2, record->source);
    TEST_ASSERT_EQUAL_UINT8(3, record->severity);
    TEST_ASSERT_EQUAL_UINT32(120, record->duration_seconds);
    TEST_ASSERT_EQUAL_INT32(-45, record->value);
    TEST_ASSERT_EQUAL_UINT8(ND_EVENT_POWER_OFF, record->kind);
    TEST_ASSERT_EQUAL_UINT16(1, objects.event.log_codes[0]);
}

static void test_event_data_objects(void)
{
    static nd_idis_objects_t objects;
    objects = (nd_idis_objects_t){0};
    nd_idis_event_init(&objects.event, nd_idis_event_rules,
                       nd_idis_event_rule_count);
    objects.event.counters[1] = 5;

    uint8_t buffer[64];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_DATA,
                                            &ND_OBIS_EVENT_COUNTERS[1], 2,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT8(0x06, buffer[0]);
    TEST_ASSERT_EQUAL_UINT32(5, ((uint32_t)buffer[1] << 24)
                                    | ((uint32_t)buffer[2] << 16)
                                    | ((uint32_t)buffer[3] << 8) | buffer[4]);

    uint8_t set_buffer[8];
    nd_axdr_writer_t set;
    nd_axdr_writer_init(&set, set_buffer, sizeof(set_buffer));
    nd_axdr_put_tag(&set, ND_AXDR_DOUBLE_LONG_UNSIGNED);
    nd_axdr_put_u32(&set, 0x12345678u);
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, set_buffer, set.len);
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_set(&objects, 16, ND_IC_DATA,
                                            &ND_OBIS_ALARM_FILTER_1, 2, &in));
    TEST_ASSERT_EQUAL_UINT32(0x12345678u, objects.event.alarm.filters[0]);

    nd_axdr_writer_init(&set, set_buffer, sizeof(set_buffer));
    nd_axdr_put_tag(&set, ND_AXDR_DOUBLE_LONG_UNSIGNED);
    nd_axdr_put_u32(&set, 0xA5A5A5A5u);
    nd_axdr_reader_init(&in, set_buffer, set.len);
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_set(&objects, 16, ND_IC_DATA,
                                            &ND_OBIS_ALARM_DESCRIPTOR_2, 2,
                                            &in));
    TEST_ASSERT_EQUAL_UINT32(0xA5A5A5A5u, objects.event.descriptors[1]);

    nd_axdr_writer_init(&set, set_buffer, sizeof(set_buffer));
    nd_axdr_put_tag(&set, ND_AXDR_DOUBLE_LONG_UNSIGNED);
    nd_axdr_put_u32(&set, 0x00000042u);
    nd_axdr_reader_init(&in, set_buffer, set.len);
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_set(&objects, 16, ND_IC_DATA,
                                            &ND_OBIS_ERROR_REGISTER, 2, &in));
    TEST_ASSERT_EQUAL_UINT32(0x42u, objects.event.error_register);

    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_DATA,
                                            &ND_OBIS_ALARM_REGISTER_2, 2, NULL,
                                            &out));
    TEST_ASSERT_EQUAL_UINT8(0x06, buffer[0]);

    objects.ldn_len = 16;
    for (uint8_t index = 0; index < 16; index++) {
        objects.ldn[index] = (uint8_t)('A' + index);
    }
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_DATA,
                                            &ND_OBIS_LDN, 2, NULL, &out));
    TEST_ASSERT_EQUAL_UINT8(ND_AXDR_OCTET_STRING, buffer[0]);
    TEST_ASSERT_EQUAL_UINT8(16, buffer[1]);
    TEST_ASSERT_EQUAL_UINT8('A', buffer[2]);

    objects.device_id_len[0] = 8;
    memcpy(objects.device_id[0], "DEV00001", 8);
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_DATA,
                                            &ND_OBIS_DEVICE_IDS[0], 2, NULL,
                                            &out));
    TEST_ASSERT_EQUAL_UINT8(8, buffer[1]);
    TEST_ASSERT_EQUAL_MEMORY("DEV00001", buffer + 2, 8);

    uint8_t text[] = {ND_AXDR_OCTET_STRING, 5, 'H', 'E', 'L', 'L', 'O'};
    nd_axdr_reader_init(&in, text, sizeof(text));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_set(&objects, 16, ND_IC_DATA,
                                            &ND_OBIS_CONSUMER_TEXT, 2, &in));
    TEST_ASSERT_EQUAL_UINT8(5, objects.consumer_text_len);
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_DATA,
                                            &ND_OBIS_CONSUMER_TEXT, 2, NULL,
                                            &out));
    TEST_ASSERT_EQUAL_UINT8(5, buffer[1]);
    TEST_ASSERT_EQUAL_MEMORY("HELLO", buffer + 2, 5);

    uint8_t mbus_id[] = {ND_AXDR_OCTET_STRING, 4, 'M', 'B', '1', '0'};
    nd_axdr_reader_init(&in, mbus_id, sizeof(mbus_id));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_set(&objects, 16, ND_IC_DATA,
                                            &ND_OBIS_MBUS_DEVICE_IDS[0][0], 2,
                                            &in));
    TEST_ASSERT_EQUAL_UINT8(4, objects.mbus.device_id_len[0][0]);
    TEST_ASSERT_EQUAL_MEMORY("MB10", objects.mbus.device_id[0][0], 4);
}


static void test_communication_events_26_to_29(void)
{
    nd_idis_objects_t objects = {0};
    nd_idis_event_init(&objects.event, nd_idis_event_rules,
                       nd_idis_event_rule_count);

    nd_idis_event_communication(&objects.event, ND_IDIS_COMMUNICATION_REMOTE,
                                1);
    TEST_ASSERT_EQUAL_UINT8(26, objects.event.latest_event_code);
    TEST_ASSERT_EQUAL_UINT8(
        26, nd_idis_event_latest_code(&objects.event,
                                      ND_IDIS_EVENT_LOG_COMMUNICATION));
    nd_idis_event_communication(&objects.event, ND_IDIS_COMMUNICATION_REMOTE,
                                0);
    nd_idis_event_communication(&objects.event, ND_IDIS_COMMUNICATION_LOCAL,
                                1);
    nd_idis_event_communication(&objects.event, ND_IDIS_COMMUNICATION_LOCAL,
                                0);
    TEST_ASSERT_EQUAL_UINT8(29, objects.event.latest_event_code);
    TEST_ASSERT_EQUAL_UINT16(
        4, nd_event_log_count(nd_event_log_of(&objects.event.log)));
    TEST_ASSERT_EQUAL_UINT32(4, objects.event.counters[0]);
}

static int data_obis_in_canonical_table(const nd_obis_t *ln)
{
    uint8_t raw[6];
    for (size_t i = 0; i < 6u; i++) {
        raw[i] = ((const uint8_t *)ln)[i];
    }
    return nd_idis_obis_supported(raw);
}

static void test_generated_data_table_matches_frozen_golden(void)
{
    TEST_ASSERT_EQUAL_UINT32(68u, ND_IDIS_DATA_COUNT);
    TEST_ASSERT_EQUAL_UINT32(7u, ND_IDIS_DATA_PROFILE_TARGET_COUNT);
    TEST_ASSERT_EQUAL_UINT32(68u, sizeof(k_frozen_data_rows)
                                    / sizeof(k_frozen_data_rows[0]));
    TEST_ASSERT_EQUAL_UINT32(7u,
                             sizeof(k_frozen_data_profile_targets)
                                 / sizeof(k_frozen_data_profile_targets[0]));
    for (uint32_t i = 0; i < ND_IDIS_DATA_COUNT; i++) {
        const nd_data_row_t *actual = &nd_data_rows[i];
        const nd_data_row_t *frozen = &k_frozen_data_rows[i];
        TEST_ASSERT_EQUAL_UINT8_ARRAY((const uint8_t *)&frozen->ln,
                                       (const uint8_t *)&actual->ln, 6);
        TEST_ASSERT_EQUAL_UINT8(frozen->kind, actual->kind);
        TEST_ASSERT_EQUAL_UINT8(frozen->index, actual->index);
        TEST_ASSERT_EQUAL_UINT8(frozen->flags, actual->flags);
        TEST_ASSERT_EQUAL_UINT8(frozen->aux, actual->aux);
        TEST_ASSERT_TRUE(data_obis_in_canonical_table(&actual->ln));
    }
    for (uint32_t i = 0; i < ND_IDIS_DATA_PROFILE_TARGET_COUNT; i++) {
        const nd_obis_t *actual = &nd_data_profile_targets[i];
        const nd_obis_t *frozen = &k_frozen_data_profile_targets[i];
        TEST_ASSERT_EQUAL_UINT8_ARRAY((const uint8_t *)frozen,
                                       (const uint8_t *)actual, 6);
        TEST_ASSERT_TRUE(data_obis_in_canonical_table(actual));
    }
    uint32_t capture_count = 0u;
    const nd_obis_t alarm1 = {0, 0, 97, 98, 0, 255};
    const nd_obis_t counter1 = {0, 0, 96, 15, 0, 255};
    for (uint32_t i = 0; i < ND_IDIS_DATA_COUNT; i++) {
        if ((nd_data_rows[i].flags & ND_DATA_FLAG_CAPTURE_U32) == 0u) {
            continue;
        }
        capture_count++;
        TEST_ASSERT_TRUE(memcmp(&nd_data_rows[i].ln, &alarm1, 6) == 0
                         || memcmp(&nd_data_rows[i].ln, &counter1, 6) == 0);
    }
    TEST_ASSERT_EQUAL_UINT32(2u, capture_count);
}

static void test_generated_data_table_holds_invariants(void)
{
    static const uint8_t min_index[16] = {
        0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
        0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    };
    static const uint8_t max_index[16] = {
        0u, 1u, 2u, 2u, 0u, 6u, 0u, 11u,
        5u, 1u, 1u, 1u, 0u, 5u, 3u, 0u,
    };

    TEST_ASSERT_TRUE(ND_IDIS_DATA_COUNT > 0u);
    TEST_ASSERT_TRUE(ND_IDIS_DATA_COUNT <= 255u);
    TEST_ASSERT_TRUE(ND_IDIS_DATA_PROFILE_TARGET_COUNT > 0u);
    TEST_ASSERT_TRUE(ND_IDIS_DATA_PROFILE_TARGET_COUNT <= 255u);
    for (uint32_t i = 0; i < ND_IDIS_DATA_PROFILE_TARGET_COUNT; i++) {
        for (uint32_t j = i + 1u; j < ND_IDIS_DATA_PROFILE_TARGET_COUNT;
             j++) {
            TEST_ASSERT_FALSE(memcmp(&nd_data_profile_targets[i],
                                     &nd_data_profile_targets[j],
                                     sizeof(nd_obis_t)) == 0);
        }
    }
    for (uint32_t i = 0; i < ND_IDIS_DATA_COUNT; i++) {
        const nd_data_row_t *row = &nd_data_rows[i];
        TEST_ASSERT_TRUE(row->kind >= 1u && row->kind <= 15u);
        if (i > 0u) {
            TEST_ASSERT_TRUE(memcmp(&nd_data_rows[i - 1u].ln, &row->ln,
                                    sizeof(nd_obis_t)) < 0);
        }
        if (row->kind == 4u) {
            TEST_ASSERT_TRUE(row->index < ND_IDIS_DATA_PROFILE_TARGET_COUNT);
        } else {
            TEST_ASSERT_TRUE(row->index >= min_index[row->kind]);
            TEST_ASSERT_TRUE(row->index <= max_index[row->kind]);
        }
        if (row->kind == 14u) {
            TEST_ASSERT_TRUE(row->aux <= 1u);
        } else {
            TEST_ASSERT_EQUAL_UINT8(0u, row->aux);
        }
        if ((row->kind == 7u && row->index != 0u)
            || (row->kind != 6u && row->kind != 7u
                && row->kind != 8u && row->kind != 11u
                && row->kind != 14u)) {
            TEST_ASSERT_EQUAL_UINT8(0u, row->flags);
        } else if (row->kind == 6u || row->kind == 7u) {
            TEST_ASSERT_EQUAL_UINT8(0u,
                                    (uint8_t)(row->flags
                                              & ~ND_DATA_FLAG_CAPTURE_U32));
        } else {
            TEST_ASSERT_EQUAL_UINT8(0u,
                                    (uint8_t)(row->flags
                                              & ~ND_DATA_FLAG_WRITABLE));
        }
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_event_log_uses_profile_store);
    RUN_TEST(test_event_raise_updates_object_alarm_and_counter);
    RUN_TEST(test_event_state_persists_log_and_status);
    RUN_TEST(test_event_save_matches_persisted_record);
    RUN_TEST(test_event_raise_ex_keeps_business_fields);
    RUN_TEST(test_event_data_objects);
    RUN_TEST(test_communication_events_26_to_29);
    RUN_TEST(test_generated_data_table_matches_frozen_golden);
    RUN_TEST(test_generated_data_table_holds_invariants);
    return UNITY_END();
}
