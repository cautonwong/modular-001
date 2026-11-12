#include "unity.h"

#include "targets/idis_ip_meter/cosem/classes/nd_ic_script_table.h"
#include "targets/idis_ip_meter/cosem/nd_cosem_classes.h"
#include "targets/idis_ip_meter/cosem/nd_cosem_port.h"
#include "targets/idis_ip_meter/cosem/nd_idis_objects.h"
#include "targets/idis_ip_meter/mapper_idis/nd_idis_ids.h"

static nd_idis_objects_t objects;
static nd_clock_port_t clock_port;
static nd_cosem_port_t port;

static int fake_clock(void *ctx, nd_dlms_datetime_t *now)
{
    (void)ctx;
    *now = (nd_dlms_datetime_t){.year = 2026, .month = 11, .day = 11};
    return 0;
}

void setUp(void)
{
    objects = (nd_idis_objects_t){0};
    clock_port = (nd_clock_port_t){.ctx = NULL, .read = fake_clock};
    objects.clock.port = &clock_port;
    nd_disconnect_init(&objects.disconnect, 2, NULL);
    nd_idis_script_init(&objects.scripts);
    port = (nd_cosem_port_t){
        .ctx = &objects,
        .get = nd_cosem_port_get,
        .set = nd_cosem_port_set,
        .action = nd_cosem_port_action,
    };
    nd_idis_script_bind_port(&objects.scripts, &port);
}

void tearDown(void) {}

static int execute_script(const nd_obis_t *table, uint16_t script_id)
{
    uint8_t buffer[4];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    nd_axdr_put_tag(&out, ND_AXDR_LONG_UNSIGNED);
    nd_axdr_put_u16(&out, script_id);
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, buffer, out.len);
    return nd_cosem_port_action(&objects, 16, ND_IC_SCRIPT_TABLE, table, 1,
                                &in, NULL);
}

static void test_get_logical_name(void)
{
    uint8_t buffer[16];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_SCRIPT_TABLE,
                                            &ND_OBIS_SCRIPT_DISCONNECT, 1,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT8(ND_AXDR_OCTET_STRING, buffer[0]);
    TEST_ASSERT_EQUAL_UINT8(6, buffer[1]);
    TEST_ASSERT_EQUAL_UINT8_ARRAY((const uint8_t *)&ND_OBIS_SCRIPT_DISCONNECT,
                                  buffer + 2, 6);
}

static void test_get_scripts_structure(void)
{
    uint8_t buffer[256];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_SCRIPT_TABLE,
                                            &ND_OBIS_SCRIPT_DISCONNECT, 2,
                                            NULL, &out));
    size_t index = 0;
    TEST_ASSERT_EQUAL_UINT8(ND_AXDR_ARRAY, buffer[index++]);
    TEST_ASSERT_EQUAL_UINT8(4, buffer[index++]); /* four scripts */
    TEST_ASSERT_EQUAL_UINT8(ND_AXDR_STRUCTURE, buffer[index++]);
    TEST_ASSERT_EQUAL_UINT8(2, buffer[index++]);
    TEST_ASSERT_EQUAL_UINT8(ND_AXDR_LONG_UNSIGNED, buffer[index++]);
    TEST_ASSERT_EQUAL_UINT8(0, buffer[index++]);
    TEST_ASSERT_EQUAL_UINT8(1, buffer[index++]); /* script id 1 */
    TEST_ASSERT_EQUAL_UINT8(ND_AXDR_ARRAY, buffer[index++]);
    TEST_ASSERT_EQUAL_UINT8(1, buffer[index++]); /* one action */
    TEST_ASSERT_EQUAL_UINT8(ND_AXDR_STRUCTURE, buffer[index++]);
    TEST_ASSERT_EQUAL_UINT8(5, buffer[index++]);
    TEST_ASSERT_EQUAL_UINT8(ND_AXDR_ENUM, buffer[index++]);
    TEST_ASSERT_EQUAL_UINT8(1, buffer[index++]); /* SET */
    TEST_ASSERT_EQUAL_UINT8(ND_AXDR_UNSIGNED, buffer[index++]);
    TEST_ASSERT_EQUAL_UINT8(0, buffer[index++]);
    TEST_ASSERT_EQUAL_UINT8(70, buffer[index++]); /* disconnect control */
}

static void test_disconnect_scripts_change_state(void)
{
    /* Script 1 sets control_state 2 = local disconnect. */
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          execute_script(&ND_OBIS_SCRIPT_DISCONNECT, 1));
    TEST_ASSERT_EQUAL_UINT8(ND_DISCONNECT_READY_FOR_RECONNECTION,
                            objects.disconnect.control_state);
    /* Script 2 sets control_state 1 = local reconnect. */
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          execute_script(&ND_OBIS_SCRIPT_DISCONNECT, 2));
    TEST_ASSERT_EQUAL_UINT8(ND_DISCONNECT_CONNECTED,
                            objects.disconnect.control_state);
    /* Script 3 is the remote_disconnect method. */
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          execute_script(&ND_OBIS_SCRIPT_DISCONNECT, 3));
    TEST_ASSERT_EQUAL_UINT8(ND_DISCONNECT_DISCONNECTED,
                            objects.disconnect.control_state);
    /* Script 4 is the remote_connect method. */
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          execute_script(&ND_OBIS_SCRIPT_DISCONNECT, 4));
    TEST_ASSERT_EQUAL_UINT8(ND_DISCONNECT_CONNECTED,
                            objects.disconnect.control_state);
}

static void test_unknown_script_and_empty_table(void)
{
    TEST_ASSERT_EQUAL_INT(ND_ERR_OPERATION_NOT_POSSIBLE,
                          execute_script(&ND_OBIS_SCRIPT_DISCONNECT, 99));
    TEST_ASSERT_EQUAL_INT(ND_ERR_OPERATION_NOT_POSSIBLE,
                          execute_script(&ND_OBIS_SCRIPT_MBUS_PROFILE_CONTROL,
                                         1));
    TEST_ASSERT_EQUAL_INT(ND_ERR_OBJECT_UNDEFINED,
                          execute_script(&(nd_obis_t){9, 9, 9, 9, 9, 9}, 1));
}

static void test_multiple_actions_per_script(void)
{
    /* Tariffication script 1 has three actions; the first target
     * (register activation mask) has no handler, so the script must fail
     * without touching the disconnect control. */
    TEST_ASSERT_EQUAL_INT(ND_ERR_OPERATION_NOT_POSSIBLE,
                          execute_script(&ND_OBIS_SCRIPT_TARIFF, 1));
    TEST_ASSERT_EQUAL_UINT8(ND_DISCONNECT_CONNECTED,
                            objects.disconnect.control_state);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_get_logical_name);
    RUN_TEST(test_get_scripts_structure);
    RUN_TEST(test_disconnect_scripts_change_state);
    RUN_TEST(test_unknown_script_and_empty_table);
    RUN_TEST(test_multiple_actions_per_script);
    return UNITY_END();
}
