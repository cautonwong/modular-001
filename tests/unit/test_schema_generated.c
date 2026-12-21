#include "unity.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/protocol/dl698/nd698_types.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/object/generated/nd_obj_catalog_ids.h"
#include "components/profiles/stategrid_single/object/generated/nd_persist_layout.h"
#include "components/profiles/stategrid_single/object/generated/nd_schema_compliance.h"
#include "components/profiles/idis_pack3/mapper_idis/generated/nd_idis_obis_table.h"

/* The generator's runtime private row shapes; the golden test only inspects
 * the generated const tables. */
typedef struct {
    uint16_t src;
    uint16_t index;
    uint8_t len;
} param_item_t;

typedef struct {
    uint16_t id;
    uint8_t tag;
    uint8_t len;
    uint16_t index;
} param_get4300_item_t;

#include "components/profiles/stategrid_single/object/generated/meta/nd_obj_variable_scalers.inc"
#include "components/profiles/stategrid_single/object/generated/meta/nd_obj_prepaid_oi.inc"
#include "components/profiles/stategrid_single/object/generated/meta/nd_obj_event_oad_list.inc"
#include "components/profiles/stategrid_single/object/generated/meta/nd_obj_record_heads.inc"
#include "components/profiles/stategrid_single/object/generated/meta/nd_obj_parameter_tables.inc"

/* Native C11 tables; this test proves the checked-in bytes are consistent
 * with the C invariants and with the migration codec. */
int nd_persist_legacy_energy_migrate(const void *blob, size_t length,
                                     unsigned from_version,
                                     legacy_energy_record_t *out);

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_meta_layout_is_natural(void)
{
    TEST_ASSERT_EQUAL_size_t(6, sizeof(nd_obj_meta_t));
    TEST_ASSERT_EQUAL_size_t(2, _Alignof(nd_obj_meta_t));
}

static void test_698_compliance_keys_are_sorted_and_typed(void)
{
    size_t i;

    TEST_ASSERT_TRUE(ND_SG698_COMPLIANCE_COUNT > 0u);
    for (i = 1; i < ND_SG698_COMPLIANCE_COUNT; i++) {
        /* The same OAD may exist for two accesses; within one access the key
         * is unique and the table is ascending. */
        TEST_ASSERT_TRUE(nd_sg698_compliance[i - 1].key
                         <= nd_sg698_compliance[i].key);
        if (nd_sg698_compliance[i - 1].key
            == nd_sg698_compliance[i].key) {
            TEST_ASSERT_TRUE(nd_sg698_compliance[i - 1].access
                             != nd_sg698_compliance[i].access);
        }
    }
    for (i = 0; i < ND_SG698_COMPLIANCE_COUNT; i++) {
        TEST_ASSERT_TRUE(nd_sg698_compliance[i].access < 3u);
        TEST_ASSERT_TRUE(nd_sg698_compliance[i].kind < ND_OBJ_KIND_COUNT);
        TEST_ASSERT_TRUE(nd_sg698_compliance[i].format < ND_OBJ_FMT_COUNT);
        TEST_ASSERT_TRUE(nd_sg698_compliance[i].dar != 0u);
    }
    for (i = 0; i < sizeof(nd_sg698_boundary) / sizeof(nd_sg698_boundary[0]);
         i++) {
        TEST_ASSERT_TRUE(nd_sg698_boundary[i].access < 3u);
        TEST_ASSERT_TRUE(nd_sg698_boundary[i].dar != 0u);
    }
}

static void test_645_compliance_keys_are_sorted(void)
{
    size_t i;

    TEST_ASSERT_EQUAL_UINT32(111u, ND_SG645_COMPLIANCE_COUNT);
    for (i = 1; i < ND_SG645_COMPLIANCE_COUNT; i++) {
        TEST_ASSERT_TRUE(nd_sg645_compliance[i - 1]
                         < nd_sg645_compliance[i]);
    }
}

static void test_idis_obis_table_is_sorted_and_unique(void)
{
    size_t i;

    TEST_ASSERT_EQUAL_UINT32(245u, ND_IDIS_OBIS_COUNT);
    for (i = 1; i < ND_IDIS_OBIS_COUNT; i++) {
        TEST_ASSERT_EQUAL_INT(-1, nd_idis_obis_cmp(nd_idis_obis_keys[i - 1],
                                                   nd_idis_obis_keys[i]));
    }
    {
        static const uint8_t clock[6] = { 0, 0, 1, 0, 0, 255 };
        TEST_ASSERT_TRUE(nd_idis_obis_supported(clock));
    }
}

static void check_record_head(const uint32_t *head, size_t words)
{
    TEST_ASSERT_TRUE(words >= 2u && words <= 33u);
    TEST_ASSERT_TRUE(head[0] >= 1u && head[0] <= 32u);
    TEST_ASSERT_EQUAL_UINT32(head[0] + 1u, words);
    for (size_t i = 1; i < words; i++) {
        for (size_t j = i + 1u; j < words; j++) {
            TEST_ASSERT_TRUE(head[i] != head[j]);
        }
    }
}

static void test_sg698_metadata_tables_are_valid_and_unique(void)
{
    size_t i;
    size_t j;

    TEST_ASSERT_EQUAL_UINT32(15u, ND_OBJ_VARIABLE_SCALER_COUNT);
    TEST_ASSERT_EQUAL_UINT32(27u, ND_OBJ_PREPAID_OI_COUNT);
    TEST_ASSERT_EQUAL_UINT32(23u, ND_OBJ_EVENT_OAD_COUNT);
    TEST_ASSERT_EQUAL_UINT32(16u, ND_OBJ_PARAM_ITEM_COUNT);
    TEST_ASSERT_EQUAL_UINT32(10u, ND_OBJ_PARAM_4300_ITEM_COUNT);
    TEST_ASSERT_EQUAL_UINT32(ND_OBJ_VARIABLE_SCALER_COUNT,
                             sizeof(variable_scalers)
                                 / sizeof(variable_scalers[0]));
    TEST_ASSERT_EQUAL_UINT32(ND_OBJ_PREPAID_OI_COUNT,
                             sizeof(prepaid_oi) / sizeof(prepaid_oi[0]));
    TEST_ASSERT_EQUAL_UINT32(ND_OBJ_EVENT_OAD_COUNT,
                             sizeof(event_oad_list)
                                 / sizeof(event_oad_list[0]));
    TEST_ASSERT_EQUAL_UINT32(ND_OBJ_PARAM_ITEM_COUNT,
                             sizeof(param_items) / sizeof(param_items[0]));
    TEST_ASSERT_EQUAL_UINT32(ND_OBJ_PARAM_4300_ITEM_COUNT,
                             sizeof(param_get4300_items)
                                 / sizeof(param_get4300_items[0]));
    for (i = 0; i < ND_OBJ_VARIABLE_SCALER_COUNT; i++) {
        TEST_ASSERT_TRUE(variable_scalers[i].convert >= -128
                         && variable_scalers[i].convert <= 127);
        TEST_ASSERT_TRUE(variable_scalers[i].unit <= 255u);
        for (j = i + 1u; j < ND_OBJ_VARIABLE_SCALER_COUNT; j++) {
            TEST_ASSERT_TRUE(variable_scalers[i].oi
                             != variable_scalers[j].oi);
        }
    }
    for (i = 0; i < ND_OBJ_PREPAID_OI_COUNT; i++) {
        for (j = i + 1u; j < ND_OBJ_PREPAID_OI_COUNT; j++) {
            TEST_ASSERT_TRUE(prepaid_oi[i] != prepaid_oi[j]);
        }
    }
    for (i = 0; i < ND_OBJ_EVENT_OAD_COUNT; i++) {
        for (j = i + 1u; j < ND_OBJ_EVENT_OAD_COUNT; j++) {
            TEST_ASSERT_TRUE(event_oad_list[i] != event_oad_list[j]);
        }
    }
    for (i = 0; i < ND_OBJ_PARAM_ITEM_COUNT; i++) {
        TEST_ASSERT_TRUE(param_items[i].len >= 1u);
        for (j = i + 1u; j < ND_OBJ_PARAM_ITEM_COUNT; j++) {
            TEST_ASSERT_TRUE(param_items[i].src != param_items[j].src);
        }
    }
    for (i = 0; i < ND_OBJ_PARAM_4300_ITEM_COUNT; i++) {
        TEST_ASSERT_TRUE(param_get4300_items[i].len >= 1u);
        for (j = i + 1u; j < ND_OBJ_PARAM_4300_ITEM_COUNT; j++) {
            TEST_ASSERT_TRUE(param_get4300_items[i].id
                             != param_get4300_items[j].id);
        }
    }
    TEST_ASSERT_EQUAL_UINT32(head_freez[0] + 1u,
                             sizeof(head_freez) / sizeof(head_freez[0]));
    TEST_ASSERT_EQUAL_UINT32(head_t0[0] + 1u,
                             sizeof(head_t0) / sizeof(head_t0[0]));
    check_record_head(head_freez,
                      sizeof(head_freez) / sizeof(head_freez[0]));
    check_record_head(head_t0, sizeof(head_t0) / sizeof(head_t0[0]));
    check_record_head(head_t1, sizeof(head_t1) / sizeof(head_t1[0]));
    check_record_head(head_t3, sizeof(head_t3) / sizeof(head_t3[0]));
    check_record_head(head_t4, sizeof(head_t4) / sizeof(head_t4[0]));
    check_record_head(head_t5, sizeof(head_t5) / sizeof(head_t5[0]));
    check_record_head(head_t6, sizeof(head_t6) / sizeof(head_t6[0]));
    check_record_head(head_t9, sizeof(head_t9) / sizeof(head_t9[0]));
}

static void test_persistence_golden_and_versioned_migration(void)
{
    legacy_energy_record_t record;
    uint8_t blob[sizeof(nd_persist_legacy_energy_golden)];
    uint8_t bad_version[sizeof(blob)];

    TEST_ASSERT_EQUAL_size_t(172, sizeof(nd_persist_legacy_energy_golden));
    TEST_ASSERT_EQUAL_size_t(172, sizeof(legacy_energy_record_t));
    TEST_ASSERT_EQUAL_INT(0, nd_persist_legacy_energy_migrate(
                                 nd_persist_legacy_energy_golden,
                                 sizeof(nd_persist_legacy_energy_golden), 0,
                                 &record));
    TEST_ASSERT_EQUAL_MEMORY(nd_persist_legacy_energy_golden, &record,
                             sizeof(record));

    memcpy(blob, nd_persist_legacy_energy_golden, sizeof(blob));
    TEST_ASSERT_EQUAL_INT(0, nd_persist_legacy_energy_migrate(
                                 blob, sizeof(blob), 0, &record));
    memcpy(bad_version, blob, sizeof(bad_version));
    TEST_ASSERT_EQUAL_INT(-1, nd_persist_legacy_energy_migrate(
                                  bad_version, sizeof(bad_version), 1,
                                  &record));
    TEST_ASSERT_EQUAL_INT(-1, nd_persist_legacy_energy_migrate(
                                  bad_version, sizeof(bad_version) - 1, 0,
                                  &record));
}

static void assert_u32_array(const uint32_t *actual, size_t actual_count,
                             const uint32_t *expected, size_t expected_count)
{
    size_t i;

    TEST_ASSERT_EQUAL_UINT32(expected_count, actual_count);
    for (i = 0; i < expected_count; i++) {
        TEST_ASSERT_EQUAL_HEX32(expected[i], actual[i]);
    }
}

static void test_sg698_variable_scalers_golden(void)
{
    static const struct {
        uint16_t oi;
        int8_t convert;
        uint8_t unit;
    } golden[] = {
        { 0x2000, -1, 38 }, { 0x2001, -3, 36 }, { 0x2004, -1, 27 },
        { 0x2006, -1, 29 }, { 0x2007, -1, 27 }, { 0x200A, -3, 255 },
        { 0x200F, -2, 47 }, { 0x2010, -1, 9 }, { 0x2011, -2, 38 },
        { 0x2013, 0, 6 }, { 0x2014, 0, 255 }, { 0x2015, 0, 0 },
        { 0x2031, -2, 33 }, { 0x2040, 0, 255 }, { 0x2041, 0, 255 },
    };
    size_t i;

    TEST_ASSERT_EQUAL_UINT32(15u, ND_OBJ_VARIABLE_SCALER_COUNT);
    TEST_ASSERT_EQUAL_UINT32(sizeof(golden) / sizeof(golden[0]),
                             sizeof(variable_scalers)
                                 / sizeof(variable_scalers[0]));
    for (i = 0; i < sizeof(golden) / sizeof(golden[0]); i++) {
        TEST_ASSERT_EQUAL_HEX16(golden[i].oi, variable_scalers[i].oi);
        TEST_ASSERT_EQUAL_INT8(golden[i].convert,
                               variable_scalers[i].convert);
        TEST_ASSERT_EQUAL_UINT8(golden[i].unit, variable_scalers[i].unit);
    }
}

static void test_sg698_prepaid_oi_golden(void)
{
    static const uint16_t golden[] = {
        0x201A, 0x201B, 0x201C, 0x202C, 0x202D, 0x202E, 0x2032,
        0x3024, 0x3025, 0x3027, 0x3028, 0x3029,
        0x400A, 0x400B, 0x400D, 0x4018, 0x4019, 0x401A, 0x401B,
        0x401E, 0x401F, 0x4020, 0x4021, 0x4022,
        0x500A, 0x500B, 0x5011,
    };
    size_t i;

    TEST_ASSERT_EQUAL_UINT32(27u, ND_OBJ_PREPAID_OI_COUNT);
    TEST_ASSERT_EQUAL_UINT32(sizeof(golden) / sizeof(golden[0]),
                             sizeof(prepaid_oi) / sizeof(prepaid_oi[0]));
    for (i = 0; i < sizeof(golden) / sizeof(golden[0]); i++) {
        TEST_ASSERT_EQUAL_HEX16(golden[i], prepaid_oi[i]);
    }
}

static void test_sg698_event_oad_list_golden(void)
{
    static const uint32_t golden[] = {
        0x30050700u, 0x30110200u, 0x30120200u, 0x30130200u,
        0x30150200u, 0x30160200u, 0x30170200u, 0x30180200u,
        0x30190200u, 0x301A0200u, 0x301B0200u, 0x301F0200u,
        0x30200200u, 0x30210200u, 0x30220200u, 0x30260200u,
        0x302B0200u, 0x302C0200u, 0x302E0200u, 0x302F0200u,
        0x303C0200u, 0x30400200u, 0xFF310000u,
    };
    size_t i;

    TEST_ASSERT_EQUAL_UINT32(23u, ND_OBJ_EVENT_OAD_COUNT);
    TEST_ASSERT_EQUAL_UINT32(sizeof(golden) / sizeof(golden[0]),
                             sizeof(event_oad_list)
                                 / sizeof(event_oad_list[0]));
    for (i = 0; i < sizeof(golden) / sizeof(golden[0]); i++) {
        TEST_ASSERT_EQUAL_HEX32(golden[i], event_oad_list[i]);
    }
}

static void test_sg698_record_heads_golden(void)
{
    static const uint32_t freez[] = { 2u, 0x20230200u, 0x20210200u };
    static const uint32_t t0[] = { 5u, 0x20220200u, 0x201E0200u,
                                   0x20200200u, 0x20240200u, 0x33000200u };
    static const uint32_t t1[] = { 4u, 0x20220200u, 0x201E0200u,
                                   0x20200200u, 0x33000200u };
    static const uint32_t t3[] = { 6u, 0x20220200u, 0x201E0200u,
                                   0x20200200u, 0x20240200u, 0x33000200u,
                                   0x330C0206u };
    static const uint32_t t4[] = { 6u, 0x20220200u, 0x201E0200u,
                                   0x20200200u, 0x20240200u, 0x33000200u,
                                   0x33020206u };
    static const uint32_t t5[] = { 7u, 0x20220200u, 0x201E0200u,
                                   0x20200200u, 0x20240200u, 0x33000200u,
                                   0x33140206u, 0x33140207u };
    static const uint32_t t6[] = { 7u, 0x20220200u, 0x201E0200u,
                                   0x20200200u, 0x20240200u, 0x33000200u,
                                   0x33150206u, 0x33150207u };
    static const uint32_t t9[] = { 7u, 0x20220200u, 0x201E0200u,
                                   0x20200200u, 0x20240200u, 0x33000200u,
                                   0xFFFE0000u, 0xFFFE0001u };

#define CHECK_HEAD(actual, expected)                                        \
    assert_u32_array((actual), sizeof(actual) / sizeof((actual)[0]),        \
                     (expected), sizeof(expected) / sizeof((expected)[0]))
    CHECK_HEAD(head_freez, freez);
    CHECK_HEAD(head_t0, t0);
    CHECK_HEAD(head_t1, t1);
    CHECK_HEAD(head_t3, t3);
    CHECK_HEAD(head_t4, t4);
    CHECK_HEAD(head_t5, t5);
    CHECK_HEAD(head_t6, t6);
    CHECK_HEAD(head_t9, t9);
#undef CHECK_HEAD
}

static void test_sg698_parameter_tables_golden(void)
{
    static const param_item_t golden_items[] = {
        { ND_OBJ_SRC_PARAM_BEFOR_SET_TIME, BeforSetT_Time, 7u },
        { ND_OBJ_SRC_PARAM_AFTER_SET_TIME, AfterSetT_Time, 7u },
        { ND_OBJ_SRC_PARAM_LOCATION1, Meter_Location1, 10u },
        { ND_OBJ_SRC_PARAM_LOCATION2, Meter_Location2, 10u },
        { ND_OBJ_SRC_PARAM_LOCATION3, Meter_Location3, 5u },
        { ND_OBJ_SRC_SEASONDAY_PARA, SeasonDay_Para, 1u },
        { ND_OBJ_SRC_HOLIDAY_TABLE, HoliDay_Table, 6u },
        { ND_OBJ_SRC_PARAM_BEFOR_SET_SEASON, BeforSet_SeasonT, 114u },
        { ND_OBJ_SRC_SEASON_TABLE0, Season_Table0, 3u },
        { ND_OBJ_SRC_SEASON_TABLE1, Season_Table1, 3u },
        { ND_OBJ_SRC_DAY_TABLE00, Day_Table00, 42u },
        { ND_OBJ_SRC_DAY_TABLE10, Day_Table10, 42u },
        { ND_OBJ_SRC_PARAM_BEFOR_SET_BALANCE, BeforSet_Balance, 20u },
        { ND_OBJ_SRC_BALANCE_TIME, Balance_Time, 2u },
        { ND_OBJ_SRC_PARAM_4013_22, BeforSet_WeekTab, 2u },
        { ND_OBJ_SRC_PARAM_4112_22, BeforSet_ActCom, 3u },
    };
    static const param_get4300_item_t golden_4300[] = {
        { 0x0301u, TYPE_visible_string, 4u, Factory_No },
        { 0x0302u, TYPE_visible_string, 4u, Version_SoftWare },
        { 0x0303u, TYPE_visible_string, 6u, Date_SoftWare },
        { 0x0304u, TYPE_visible_string, 4u, Version_HardWare },
        { 0x0305u, TYPE_visible_string, 6u, Date_HardWare },
        { 0x0306u, TYPE_visible_string, 8u, Extend_Info },
        { 0x0400u, TYPE_date_time_s, 7u, Produced_Date },
        { 0x0700u, TYPE_bool, 1u, FollowReport_en },
        { 0x0800u, TYPE_bool, 1u, ActiveReport_en },
        { 0x0900u, TYPE_bool, 1u, Comm_Master_en },
    };
    size_t i;

    TEST_ASSERT_EQUAL_UINT32(16u, ND_OBJ_PARAM_ITEM_COUNT);
    TEST_ASSERT_EQUAL_UINT32(10u, ND_OBJ_PARAM_4300_ITEM_COUNT);
    TEST_ASSERT_EQUAL_UINT32(sizeof(golden_items) / sizeof(golden_items[0]),
                             sizeof(param_items) / sizeof(param_items[0]));
    for (i = 0; i < sizeof(golden_items) / sizeof(golden_items[0]); i++) {
        TEST_ASSERT_EQUAL_HEX16(golden_items[i].src, param_items[i].src);
        TEST_ASSERT_EQUAL_HEX16(golden_items[i].index, param_items[i].index);
        TEST_ASSERT_EQUAL_UINT8(golden_items[i].len, param_items[i].len);
    }
    TEST_ASSERT_EQUAL_UINT32(sizeof(golden_4300) / sizeof(golden_4300[0]),
                             sizeof(param_get4300_items)
                                 / sizeof(param_get4300_items[0]));
    for (i = 0; i < sizeof(golden_4300) / sizeof(golden_4300[0]); i++) {
        TEST_ASSERT_EQUAL_HEX16(golden_4300[i].id,
                                param_get4300_items[i].id);
        TEST_ASSERT_EQUAL_UINT8(golden_4300[i].tag,
                                param_get4300_items[i].tag);
        TEST_ASSERT_EQUAL_UINT8(golden_4300[i].len,
                                param_get4300_items[i].len);
        TEST_ASSERT_EQUAL_HEX16(golden_4300[i].index,
                                param_get4300_items[i].index);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_meta_layout_is_natural);
    RUN_TEST(test_698_compliance_keys_are_sorted_and_typed);
    RUN_TEST(test_645_compliance_keys_are_sorted);
    RUN_TEST(test_idis_obis_table_is_sorted_and_unique);
    RUN_TEST(test_sg698_metadata_tables_are_valid_and_unique);
    RUN_TEST(test_persistence_golden_and_versioned_migration);
    RUN_TEST(test_sg698_variable_scalers_golden);
    RUN_TEST(test_sg698_prepaid_oi_golden);
    RUN_TEST(test_sg698_event_oad_list_golden);
    RUN_TEST(test_sg698_record_heads_golden);
    RUN_TEST(test_sg698_parameter_tables_golden);
    return UNITY_END();
}
