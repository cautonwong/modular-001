#include "unity.h"

#include <string.h>

#include "components/protocol/dlms/include/nd_axdr.h"
#include "components/profiles/idis_pack3/cosem/nd_cosem_classes.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_data.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_script_table.h"
#include "components/profiles/idis_pack3/cosem/nd_cosem_port.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_objects.h"
#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"
#include "components/profiles/idis_pack3/mapper_idis/generated/nd_idis_obis_table.h"

typedef struct {
    nd_obis_t ln;
    uint8_t slot;
    uint8_t pad;
} nd_port_calendar_row_t;

_Static_assert(sizeof(nd_port_calendar_row_t) == 8u,
               "calendar rule row must stay 8 bytes");

#include "nd_cosem_port_rules.inc"

static const nd_obis_t k_frozen_local_only_script_lns[] = {
    { 0, 0, 10, 0, 103, 255 },
    { 0, 0, 10, 0, 106, 255 },
    { 0, 0, 10, 0, 111, 255 },
    { 0, 1, 10, 0, 106, 255 },
    { 0, 1, 10, 0, 111, 255 },
};

static const nd_port_calendar_row_t k_frozen_calendar_slots[] = {
    { .ln = { 0, 0, 11, 0, 0, 255 }, .slot = 0u, .pad = 0u },
    { .ln = { 0, 0, 11, 0, 1, 255 }, .slot = 1u, .pad = 0u },
    { .ln = { 0, 0, 11, 0, 2, 255 }, .slot = 2u, .pad = 0u },
    { .ln = { 0, 0, 13, 0, 0, 255 }, .slot = 0u, .pad = 0u },
    { .ln = { 0, 0, 13, 0, 1, 255 }, .slot = 1u, .pad = 0u },
    { .ln = { 0, 0, 13, 0, 2, 255 }, .slot = 2u, .pad = 0u },
    { .ln = { 0, 1, 11, 0, 1, 255 }, .slot = 3u, .pad = 0u },
    { .ln = { 0, 1, 13, 0, 1, 255 }, .slot = 3u, .pad = 0u },
};

static const nd_obis_t k_frozen_extended_to_register_lns[] = {
    { 1, 0, 13, 3, 0, 255 },
    { 1, 0, 13, 5, 0, 255 },
};

static const nd_obis_t k_frozen_billing_profile_ln = { 0, 0, 98, 1, 0, 255 };

static nd_idis_objects_t objects;

void setUp(void)
{
    objects = (nd_idis_objects_t){0};
    nd_ic_function_control_init(&objects.functions);
    objects.access_enforced = 1;
}

void tearDown(void) {}

static uint8_t function_parameter[24];
static size_t function_parameter_len;

static void make_disable_parameter(void)
{
    nd_axdr_writer_t writer;
    nd_axdr_writer_init(&writer, function_parameter, sizeof(function_parameter));
    nd_axdr_put_array_header(&writer, 1);
    nd_axdr_put_structure_header(&writer, 2);
    nd_axdr_put_tag(&writer, ND_AXDR_OCTET_STRING);
    nd_axdr_put_length(&writer, 7);
    nd_axdr_put_octets(&writer, (const uint8_t *)"LPCAP_1", 7);
    nd_axdr_put_tag(&writer, ND_AXDR_BOOLEAN);
    nd_axdr_put_u8(&writer, 0);
    function_parameter_len = writer.len;
}

static int get_function(uint8_t sap)
{
    uint8_t buffer[64];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    return nd_cosem_port_get(&objects, sap, ND_IC_FUNCTION_CONTROL,
                             &ND_OBIS_FUNCTION_CONTROL, 2, NULL, &out);
}

static int action_function(uint8_t sap)
{
    make_disable_parameter();
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, function_parameter, function_parameter_len);
    return nd_cosem_port_action(&objects, sap, ND_IC_FUNCTION_CONTROL,
                                &ND_OBIS_FUNCTION_CONTROL, 1, &in, NULL);
}

static void test_public_sap_is_get_only(void)
{
    TEST_ASSERT_EQUAL_INT(ND_OK, get_function(16));
    TEST_ASSERT_EQUAL_INT(ND_ERR_ACCESS_DENIED, action_function(16));
}

static void test_management_sap_can_act(void)
{
    TEST_ASSERT_EQUAL_INT(ND_OK, action_function(1));
    TEST_ASSERT_EQUAL_UINT8(0, objects.functions.local.functions[0].enabled);
}

static void test_preestablished_sap_cannot_get(void)
{
    TEST_ASSERT_EQUAL_INT(ND_ERR_ACCESS_DENIED, get_function(102));
}

static void test_cip_sap_has_no_request_access(void)
{
    TEST_ASSERT_EQUAL_INT(ND_ERR_ACCESS_DENIED, get_function(103));
    TEST_ASSERT_EQUAL_INT(ND_ERR_ACCESS_DENIED, action_function(103));
}

static void test_policy_is_opt_in_for_unit_tests(void)
{
    objects.access_enforced = 0;
    TEST_ASSERT_EQUAL_INT(ND_OK, action_function(16));
    TEST_ASSERT_EQUAL_UINT8(0, objects.functions.local.functions[0].enabled);
}


static void test_remote_client_cannot_execute_local_script(void)
{
    nd_idis_script_init(&objects.scripts);
    objects.remote_client = 1;
    TEST_ASSERT_EQUAL_INT(
        ND_ERR_ACCESS_DENIED,
        nd_cosem_port_action(&objects, 1, ND_IC_SCRIPT_TABLE,
                             &ND_OBIS_SCRIPT_DISCONNECT, 1, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(
        ND_ERR_ACCESS_DENIED,
        nd_cosem_port_action(&objects, 1, ND_IC_SCRIPT_TABLE,
                             &ND_OBIS_SCRIPT_LOAD_MGMT, 1, NULL, NULL));
}


static void test_internal_script_execution_uses_management_sap(void)
{
    nd_idis_script_init(&objects.scripts);
    nd_ic_register_activation_init(&objects.activation);
    void *port = &objects;
    nd_idis_script_bind_port(&objects.scripts, port);
    int result = nd_idis_script_execute(&objects.scripts, port, 1,
                                        &ND_OBIS_SCRIPT_TARIFF, 1);
    TEST_ASSERT_EQUAL_INT(0, result);
}

static void test_generated_port_rules_match_frozen_golden(void)
{
    TEST_ASSERT_EQUAL_UINT32(5u, ND_PORT_LOCAL_ONLY_SCRIPT_COUNT);
    TEST_ASSERT_EQUAL_UINT32(8u, ND_PORT_CALENDAR_SLOT_COUNT);
    TEST_ASSERT_EQUAL_UINT32(2u, ND_PORT_EXTENDED_TO_REGISTER_COUNT);
    TEST_ASSERT_EQUAL_UINT32(5u, sizeof(k_frozen_local_only_script_lns)
                                    / sizeof(k_frozen_local_only_script_lns[0]));
    for (uint32_t i = 0; i < ND_PORT_LOCAL_ONLY_SCRIPT_COUNT; i++) {
        TEST_ASSERT_EQUAL_UINT8_ARRAY(
            (const uint8_t *)&k_frozen_local_only_script_lns[i],
            (const uint8_t *)&nd_port_local_only_script_lns[i], 6);
    }
    TEST_ASSERT_EQUAL_UINT32(8u, sizeof(k_frozen_calendar_slots)
                                    / sizeof(k_frozen_calendar_slots[0]));
    for (uint32_t i = 0; i < ND_PORT_CALENDAR_SLOT_COUNT; i++) {
        TEST_ASSERT_EQUAL_UINT8_ARRAY(
            (const uint8_t *)&k_frozen_calendar_slots[i].ln,
            (const uint8_t *)&nd_port_calendar_slots[i].ln, 6);
        TEST_ASSERT_EQUAL_UINT8(k_frozen_calendar_slots[i].slot,
                                nd_port_calendar_slots[i].slot);
        TEST_ASSERT_EQUAL_UINT8(k_frozen_calendar_slots[i].pad,
                                nd_port_calendar_slots[i].pad);
    }
    TEST_ASSERT_EQUAL_UINT32(2u, sizeof(k_frozen_extended_to_register_lns)
                                    / sizeof(k_frozen_extended_to_register_lns[0]));
    for (uint32_t i = 0; i < ND_PORT_EXTENDED_TO_REGISTER_COUNT; i++) {
        TEST_ASSERT_EQUAL_UINT8_ARRAY(
            (const uint8_t *)&k_frozen_extended_to_register_lns[i],
            (const uint8_t *)&nd_port_extended_to_register_lns[i], 6);
    }
    TEST_ASSERT_EQUAL_UINT8_ARRAY((const uint8_t *)&k_frozen_billing_profile_ln,
                                   (const uint8_t *)&nd_port_billing_profile_ln,
                                   6);
}

static void test_capture_u32_flag_matches_exactly_two_objects(void)
{
    TEST_ASSERT_EQUAL_INT(1, nd_ic_data_is_capture_u32(
                                 &ND_OBIS_ALARM_REGISTER_1));
    TEST_ASSERT_EQUAL_INT(1, nd_ic_data_is_capture_u32(
                                 &ND_OBIS_EVENT_COUNTER_1));
    TEST_ASSERT_EQUAL_INT(0, nd_ic_data_is_capture_u32(&ND_OBIS_LDN));
    TEST_ASSERT_EQUAL_INT(0, nd_ic_data_is_capture_u32(&ND_OBIS_ALARM_FILTER_1));
    TEST_ASSERT_EQUAL_INT(0, nd_ic_data_is_capture_u32(
                                 &ND_OBIS_EVENT_COUNTERS[1]));
    TEST_ASSERT_EQUAL_INT(0, nd_ic_data_is_capture_u32(NULL));
    const nd_obis_t unknown = {1, 0, 99, 7, 0, 255};
    TEST_ASSERT_EQUAL_INT(0, nd_ic_data_is_capture_u32(&unknown));
}

static int port_obis_in_canonical_table(const nd_obis_t *ln)
{
    uint8_t raw[6];
    memcpy(raw, ln, sizeof(raw));
    return nd_idis_obis_supported(raw);
}

static void test_generated_port_rules_hold_invariants(void)
{
    TEST_ASSERT_TRUE(ND_PORT_LOCAL_ONLY_SCRIPT_COUNT > 0u);
    TEST_ASSERT_TRUE(ND_PORT_LOCAL_ONLY_SCRIPT_COUNT <= 255u);
    for (uint32_t i = 0; i < ND_PORT_LOCAL_ONLY_SCRIPT_COUNT; i++) {
        TEST_ASSERT_TRUE(port_obis_in_canonical_table(
            &nd_port_local_only_script_lns[i]));
        for (uint32_t j = i + 1u; j < ND_PORT_LOCAL_ONLY_SCRIPT_COUNT; j++) {
            TEST_ASSERT_FALSE(memcmp(&nd_port_local_only_script_lns[i],
                                     &nd_port_local_only_script_lns[j],
                                     sizeof(nd_obis_t)) == 0);
        }
    }
    TEST_ASSERT_TRUE(ND_PORT_CALENDAR_SLOT_COUNT > 0u);
    TEST_ASSERT_TRUE(ND_PORT_CALENDAR_SLOT_COUNT <= 255u);
    for (uint32_t i = 0; i < ND_PORT_CALENDAR_SLOT_COUNT; i++) {
        const nd_port_calendar_row_t *row = &nd_port_calendar_slots[i];
        TEST_ASSERT_TRUE(port_obis_in_canonical_table(&row->ln));
        TEST_ASSERT_TRUE(row->slot <= 3u);
        TEST_ASSERT_EQUAL_UINT8(0u, row->pad);
        for (uint32_t j = i + 1u; j < ND_PORT_CALENDAR_SLOT_COUNT; j++) {
            TEST_ASSERT_FALSE(memcmp(&row->ln,
                                     &nd_port_calendar_slots[j].ln,
                                     sizeof(nd_obis_t)) == 0);
        }
    }
    TEST_ASSERT_TRUE(ND_PORT_EXTENDED_TO_REGISTER_COUNT > 0u);
    TEST_ASSERT_TRUE(ND_PORT_EXTENDED_TO_REGISTER_COUNT <= 255u);
    for (uint32_t i = 0; i < ND_PORT_EXTENDED_TO_REGISTER_COUNT; i++) {
        TEST_ASSERT_TRUE(port_obis_in_canonical_table(
            &nd_port_extended_to_register_lns[i]));
        for (uint32_t j = i + 1u;
             j < ND_PORT_EXTENDED_TO_REGISTER_COUNT; j++) {
            TEST_ASSERT_FALSE(memcmp(&nd_port_extended_to_register_lns[i],
                                     &nd_port_extended_to_register_lns[j],
                                     sizeof(nd_obis_t)) == 0);
        }
    }
    TEST_ASSERT_TRUE(port_obis_in_canonical_table(&nd_port_billing_profile_ln));
    TEST_ASSERT_FALSE(memcmp(&nd_port_billing_profile_ln,
                             &ND_OBIS_BILLING_PROFILE,
                             sizeof(nd_obis_t)) != 0);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_public_sap_is_get_only);
    RUN_TEST(test_management_sap_can_act);
    RUN_TEST(test_preestablished_sap_cannot_get);
    RUN_TEST(test_cip_sap_has_no_request_access);
    RUN_TEST(test_policy_is_opt_in_for_unit_tests);
    RUN_TEST(test_remote_client_cannot_execute_local_script);
    RUN_TEST(test_internal_script_execution_uses_management_sap);
    RUN_TEST(test_generated_port_rules_match_frozen_golden);
    RUN_TEST(test_generated_port_rules_hold_invariants);
    RUN_TEST(test_capture_u32_flag_matches_exactly_two_objects);
    return UNITY_END();
}
