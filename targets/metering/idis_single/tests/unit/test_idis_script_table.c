#include "unity.h"

#include <string.h>

#include "components/storage/memory/byte_store.h"
#include "components/profiles/idis_pack3/cosem/classes/nd_ic_script_table.h"
#include "components/profiles/idis_pack3/cosem/nd_cosem_classes.h"
#include "components/profiles/idis_pack3/cosem/nd_cosem_port.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_objects.h"
#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"
#include "components/profiles/idis_pack3/mapper_idis/generated/nd_idis_obis_table.h"

#include "nd_ic_script_table.inc"

typedef struct {
    nd_obis_t ln;
    uint8_t script_count;
    uint8_t first_script;
} frozen_script_table_t;

typedef struct {
    uint16_t id;
    uint8_t action_count;
    uint8_t first_action;
} frozen_script_slot_t;

static const frozen_script_table_t k_frozen_script_tables[] = {
    { .ln = { 0, 0, 10, 0, 100, 255 }, .script_count = 4u, .first_script = 0u },
    { .ln = { 0, 0, 10, 0, 1, 255 }, .script_count = 1u, .first_script = 4u },
    { .ln = { 0, 0, 10, 0, 106, 255 }, .script_count = 4u, .first_script = 5u },
    { .ln = { 0, 0, 10, 0, 103, 255 }, .script_count = 8u, .first_script = 9u },
    { .ln = { 0, 0, 10, 0, 107, 255 }, .script_count = 1u, .first_script = 17u },
    { .ln = { 0, 0, 10, 0, 108, 255 }, .script_count = 8u, .first_script = 18u },
    { .ln = { 0, 0, 10, 0, 111, 255 }, .script_count = 8u, .first_script = 26u },
    { .ln = { 0, 1, 10, 0, 106, 255 }, .script_count = 8u, .first_script = 34u },
    { .ln = { 0, 1, 10, 0, 111, 255 }, .script_count = 8u, .first_script = 42u },
    { .ln = { 0, 11, 10, 0, 110, 255 }, .script_count = 0u, .first_script = 50u },
};

static const frozen_script_slot_t k_frozen_script_slots[] = {
    { 1u, 2u, 0u },
    { 2u, 2u, 2u },
    { 3u, 2u, 4u },
    { 4u, 2u, 6u },
    { 1u, 1u, 8u },
    { 1u, 1u, 9u },
    { 2u, 1u, 10u },
    { 3u, 1u, 11u },
    { 4u, 1u, 12u },
    { 1u, 1u, 13u },
    { 2u, 1u, 14u },
    { 3u, 1u, 15u },
    { 4u, 1u, 16u },
    { 5u, 1u, 17u },
    { 6u, 1u, 18u },
    { 7u, 1u, 19u },
    { 8u, 1u, 20u },
    { 1u, 1u, 21u },
    { 1u, 1u, 22u },
    { 2u, 1u, 23u },
    { 3u, 1u, 24u },
    { 4u, 1u, 25u },
    { 5u, 1u, 26u },
    { 6u, 1u, 27u },
    { 7u, 1u, 28u },
    { 8u, 1u, 29u },
    { 1u, 1u, 30u },
    { 2u, 1u, 31u },
    { 3u, 1u, 32u },
    { 4u, 1u, 33u },
    { 5u, 1u, 34u },
    { 6u, 1u, 35u },
    { 7u, 1u, 36u },
    { 8u, 1u, 37u },
    { 1u, 1u, 38u },
    { 2u, 1u, 39u },
    { 3u, 1u, 40u },
    { 4u, 1u, 41u },
    { 5u, 1u, 42u },
    { 6u, 1u, 43u },
    { 7u, 1u, 44u },
    { 8u, 1u, 45u },
    { 1u, 1u, 46u },
    { 2u, 1u, 47u },
    { 3u, 1u, 48u },
    { 4u, 1u, 49u },
    { 5u, 1u, 50u },
    { 6u, 1u, 51u },
    { 7u, 1u, 52u },
    { 8u, 1u, 53u },
};

static const nd_script_action_t k_frozen_script_actions[] = {
    { .service_id = 1u, .class_id = 6u, .ln = { 0, 0, 14, 0, 1, 255 }, .member = 4u, .param_len = 3u, .param = { 0x09, 0x01, 0x31 } },
    { .service_id = 1u, .class_id = 6u, .ln = { 0, 0, 14, 0, 2, 255 }, .member = 4u, .param_len = 3u, .param = { 0x09, 0x01, 0x31 } },
    { .service_id = 1u, .class_id = 6u, .ln = { 0, 0, 14, 0, 1, 255 }, .member = 4u, .param_len = 3u, .param = { 0x09, 0x01, 0x32 } },
    { .service_id = 1u, .class_id = 6u, .ln = { 0, 0, 14, 0, 2, 255 }, .member = 4u, .param_len = 3u, .param = { 0x09, 0x01, 0x32 } },
    { .service_id = 1u, .class_id = 6u, .ln = { 0, 0, 14, 0, 1, 255 }, .member = 4u, .param_len = 3u, .param = { 0x09, 0x01, 0x33 } },
    { .service_id = 1u, .class_id = 6u, .ln = { 0, 0, 14, 0, 2, 255 }, .member = 4u, .param_len = 3u, .param = { 0x09, 0x01, 0x33 } },
    { .service_id = 1u, .class_id = 6u, .ln = { 0, 0, 14, 0, 1, 255 }, .member = 4u, .param_len = 3u, .param = { 0x09, 0x01, 0x34 } },
    { .service_id = 1u, .class_id = 6u, .ln = { 0, 0, 14, 0, 2, 255 }, .member = 4u, .param_len = 3u, .param = { 0x09, 0x01, 0x34 } },
    { .service_id = 2u, .class_id = 7u, .ln = { 0, 0, 98, 1, 0, 255 }, .member = 2u, .param_len = 0u },
    { .service_id = 1u, .class_id = 70u, .ln = { 0, 0, 96, 3, 10, 255 }, .member = 3u, .param_len = 2u, .param = { 0x16, 0x02 } },
    { .service_id = 1u, .class_id = 70u, .ln = { 0, 0, 96, 3, 10, 255 }, .member = 3u, .param_len = 2u, .param = { 0x16, 0x01 } },
    { .service_id = 2u, .class_id = 70u, .ln = { 0, 0, 96, 3, 10, 255 }, .member = 1u, .param_len = 0u },
    { .service_id = 2u, .class_id = 70u, .ln = { 0, 0, 96, 3, 10, 255 }, .member = 2u, .param_len = 0u },
    { .service_id = 1u, .class_id = 70u, .ln = { 0, 1, 96, 3, 10, 255 }, .member = 3u, .param_len = 2u, .param = { 0x16, 0x02 } },
    { .service_id = 1u, .class_id = 70u, .ln = { 0, 1, 96, 3, 10, 255 }, .member = 3u, .param_len = 2u, .param = { 0x16, 0x01 } },
    { .service_id = 2u, .class_id = 70u, .ln = { 0, 1, 96, 3, 10, 255 }, .member = 1u, .param_len = 0u },
    { .service_id = 2u, .class_id = 70u, .ln = { 0, 1, 96, 3, 10, 255 }, .member = 2u, .param_len = 0u },
    { .service_id = 1u, .class_id = 70u, .ln = { 0, 2, 96, 3, 10, 255 }, .member = 3u, .param_len = 2u, .param = { 0x16, 0x02 } },
    { .service_id = 1u, .class_id = 70u, .ln = { 0, 2, 96, 3, 10, 255 }, .member = 3u, .param_len = 2u, .param = { 0x16, 0x01 } },
    { .service_id = 2u, .class_id = 70u, .ln = { 0, 2, 96, 3, 10, 255 }, .member = 1u, .param_len = 0u },
    { .service_id = 2u, .class_id = 70u, .ln = { 0, 2, 96, 3, 10, 255 }, .member = 2u, .param_len = 0u },
    { .service_id = 2u, .class_id = 18u, .ln = { 0, 0, 44, 0, 0, 255 }, .member = 4u, .param_len = 2u, .param = { 0x0F, 0x00 } },
    { .service_id = 2u, .class_id = 40u, .ln = { 0, 1, 25, 9, 0, 255 }, .member = 1u, .param_len = 2u, .param = { 0x11, 0x00 } },
    { .service_id = 2u, .class_id = 40u, .ln = { 0, 2, 25, 9, 0, 255 }, .member = 1u, .param_len = 2u, .param = { 0x11, 0x00 } },
    { .service_id = 2u, .class_id = 40u, .ln = { 0, 3, 25, 9, 0, 255 }, .member = 1u, .param_len = 2u, .param = { 0x11, 0x00 } },
    { .service_id = 2u, .class_id = 40u, .ln = { 0, 4, 25, 9, 0, 255 }, .member = 1u, .param_len = 2u, .param = { 0x11, 0x00 } },
    { .service_id = 2u, .class_id = 40u, .ln = { 0, 0, 25, 9, 0, 255 }, .member = 1u, .param_len = 2u, .param = { 0x11, 0x00 } },
    { .service_id = 2u, .class_id = 40u, .ln = { 0, 7, 25, 9, 0, 255 }, .member = 1u, .param_len = 2u, .param = { 0x11, 0x00 } },
    { .service_id = 2u, .class_id = 40u, .ln = { 0, 5, 25, 9, 0, 255 }, .member = 1u, .param_len = 2u, .param = { 0x11, 0x00 } },
    { .service_id = 2u, .class_id = 40u, .ln = { 0, 6, 25, 9, 0, 255 }, .member = 1u, .param_len = 2u, .param = { 0x11, 0x00 } },
    { .service_id = 2u, .class_id = 122u, .ln = { 0, 0, 44, 1, 0, 255 }, .member = 1u, .param_len = 28u, .param = { 0x01, 0x02, 0x02, 0x02, 0x0A, 0x07, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x31, 0x03, 0x01, 0x02, 0x02, 0x0A, 0x07, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x32, 0x03, 0x01 } },
    { .service_id = 2u, .class_id = 122u, .ln = { 0, 0, 44, 1, 0, 255 }, .member = 1u, .param_len = 28u, .param = { 0x01, 0x02, 0x02, 0x02, 0x0A, 0x07, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x31, 0x03, 0x00, 0x02, 0x02, 0x0A, 0x07, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x32, 0x03, 0x00 } },
    { .service_id = 2u, .class_id = 122u, .ln = { 0, 0, 44, 1, 0, 255 }, .member = 1u, .param_len = 15u, .param = { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x07, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x31, 0x03, 0x01 } },
    { .service_id = 2u, .class_id = 122u, .ln = { 0, 0, 44, 1, 0, 255 }, .member = 1u, .param_len = 15u, .param = { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x07, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x31, 0x03, 0x00 } },
    { .service_id = 2u, .class_id = 122u, .ln = { 0, 0, 44, 1, 0, 255 }, .member = 1u, .param_len = 15u, .param = { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x07, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x32, 0x03, 0x01 } },
    { .service_id = 2u, .class_id = 122u, .ln = { 0, 0, 44, 1, 0, 255 }, .member = 1u, .param_len = 15u, .param = { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x07, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x32, 0x03, 0x00 } },
    { .service_id = 2u, .class_id = 122u, .ln = { 0, 0, 44, 1, 0, 255 }, .member = 1u, .param_len = 16u, .param = { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x49, 0x46, 0x5F, 0x4C, 0x4F, 0x5F, 0x32, 0x57, 0x03, 0x01 } },
    { .service_id = 2u, .class_id = 122u, .ln = { 0, 0, 44, 1, 0, 255 }, .member = 1u, .param_len = 16u, .param = { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x49, 0x46, 0x5F, 0x4C, 0x4F, 0x5F, 0x32, 0x57, 0x03, 0x00 } },
    { .service_id = 1u, .class_id = 70u, .ln = { 0, 1, 24, 4, 0, 255 }, .member = 3u, .param_len = 2u, .param = { 0x16, 0x02 } },
    { .service_id = 1u, .class_id = 70u, .ln = { 0, 1, 24, 4, 0, 255 }, .member = 3u, .param_len = 2u, .param = { 0x16, 0x01 } },
    { .service_id = 2u, .class_id = 70u, .ln = { 0, 1, 24, 4, 0, 255 }, .member = 1u, .param_len = 0u },
    { .service_id = 2u, .class_id = 70u, .ln = { 0, 1, 24, 4, 0, 255 }, .member = 2u, .param_len = 0u },
    { .service_id = 1u, .class_id = 70u, .ln = { 0, 2, 24, 4, 0, 255 }, .member = 3u, .param_len = 2u, .param = { 0x16, 0x02 } },
    { .service_id = 1u, .class_id = 70u, .ln = { 0, 2, 24, 4, 0, 255 }, .member = 3u, .param_len = 2u, .param = { 0x16, 0x01 } },
    { .service_id = 2u, .class_id = 70u, .ln = { 0, 2, 24, 4, 0, 255 }, .member = 1u, .param_len = 0u },
    { .service_id = 2u, .class_id = 70u, .ln = { 0, 2, 24, 4, 0, 255 }, .member = 2u, .param_len = 0u },
    { .service_id = 2u, .class_id = 122u, .ln = { 0, 1, 44, 1, 0, 255 }, .member = 1u, .param_len = 16u, .param = { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x4D, 0x31, 0x03, 0x01 } },
    { .service_id = 2u, .class_id = 122u, .ln = { 0, 1, 44, 1, 0, 255 }, .member = 1u, .param_len = 16u, .param = { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x4D, 0x31, 0x03, 0x00 } },
    { .service_id = 2u, .class_id = 122u, .ln = { 0, 1, 44, 1, 0, 255 }, .member = 1u, .param_len = 16u, .param = { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x4D, 0x32, 0x03, 0x01 } },
    { .service_id = 2u, .class_id = 122u, .ln = { 0, 1, 44, 1, 0, 255 }, .member = 1u, .param_len = 16u, .param = { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x4D, 0x32, 0x03, 0x00 } },
    { .service_id = 2u, .class_id = 122u, .ln = { 0, 1, 44, 1, 0, 255 }, .member = 1u, .param_len = 16u, .param = { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x4D, 0x33, 0x03, 0x01 } },
    { .service_id = 2u, .class_id = 122u, .ln = { 0, 1, 44, 1, 0, 255 }, .member = 1u, .param_len = 16u, .param = { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x4D, 0x33, 0x03, 0x00 } },
    { .service_id = 2u, .class_id = 122u, .ln = { 0, 1, 44, 1, 0, 255 }, .member = 1u, .param_len = 16u, .param = { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x4D, 0x34, 0x03, 0x01 } },
    { .service_id = 2u, .class_id = 122u, .ln = { 0, 1, 44, 1, 0, 255 }, .member = 1u, .param_len = 16u, .param = { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x4D, 0x34, 0x03, 0x00 } },
};

static nd_idis_objects_t objects;
static nd_clock_port_t clock_port;
static void *port;

static int fake_clock(void *ctx, nd_dlms_datetime_t *now)
{
    (void)ctx;
    *now = (nd_dlms_datetime_t){.year = 2026, .month = 11, .day = 11};
    return 0;
}

static int fake_push_send(void *ctx, uint8_t setup_index,
                          const nd_push_setup_t *setup)
{
    (void)ctx;
    (void)setup_index;
    (void)setup;
    return 0;
}

static const nd_push_port_t fake_push_port = {.ctx = NULL,
                                              .send = fake_push_send};

void setUp(void)
{
    objects = (nd_idis_objects_t){0};
    clock_port = (nd_clock_port_t){.ctx = NULL, .read = fake_clock};
    objects.clock.port = &clock_port;
    nd_disconnect_init(nd_disconnect_snapshot_of(&objects.disconnect), 2, NULL);
    nd_disconnect_init(nd_disconnect_snapshot_of(&objects.load_control_1), 2, NULL);
    nd_disconnect_init(nd_disconnect_snapshot_of(&objects.load_control_2), 2, NULL);
    for (uint8_t relay = 0; relay < 4; relay++) {
        nd_disconnect_init(nd_disconnect_snapshot_of(&objects.mbus_disconnect[relay]), 2, NULL);
    }
    nd_ic_register_activation_init(&objects.activation);
    nd_ic_function_control_init(&objects.functions);
    nd_idis_push_init(&objects.push);
    nd_push_bind_port(objects.push.state, &fake_push_port);
    nd_idis_script_init(&objects.scripts);
    port = &objects;
    nd_idis_script_bind_port(&objects.scripts, port);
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


static nd_disconnect_snapshot_view_t disconnect_view_of(
    const nd_disconnect_snapshot_storage_t *storage)
{
    nd_disconnect_snapshot_view_t view;
    nd_disconnect_snapshot_get(nd_disconnect_snapshot_of_const(storage), &view);
    return view;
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
    TEST_ASSERT_EQUAL_UINT8(ND_AXDR_LONG_UNSIGNED, buffer[index++]);
    TEST_ASSERT_EQUAL_UINT8(0, buffer[index++]);
    TEST_ASSERT_EQUAL_UINT8(70, buffer[index++]); /* disconnect control */
}

static void test_disconnect_scripts_change_state(void)
{
    /* Script 1 sets control_state 2 = local disconnect. */
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          execute_script(&ND_OBIS_SCRIPT_DISCONNECT, 1));
    TEST_ASSERT_EQUAL_UINT8(ND_DISCONNECT_READY_FOR_RECONNECTION,
                            disconnect_view_of(&objects.disconnect).control_state);
    /* Script 2 sets control_state 1 = local reconnect. */
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          execute_script(&ND_OBIS_SCRIPT_DISCONNECT, 2));
    TEST_ASSERT_EQUAL_UINT8(ND_DISCONNECT_CONNECTED,
                            disconnect_view_of(&objects.disconnect).control_state);
    /* Script 3 is the remote_disconnect method. */
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          execute_script(&ND_OBIS_SCRIPT_DISCONNECT, 3));
    TEST_ASSERT_EQUAL_UINT8(ND_DISCONNECT_DISCONNECTED,
                            disconnect_view_of(&objects.disconnect).control_state);
    /* Script 4 is the remote_connect method. */
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          execute_script(&ND_OBIS_SCRIPT_DISCONNECT, 4));
    TEST_ASSERT_EQUAL_UINT8(ND_DISCONNECT_CONNECTED,
                            disconnect_view_of(&objects.disconnect).control_state);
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
    /* Tariffication script 2 sets mask "2" on both register activation
     * objects. */
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          execute_script(&ND_OBIS_SCRIPT_TARIFF, 2));
    TEST_ASSERT_EQUAL_UINT8(1, objects.activation.energy.length);
    TEST_ASSERT_EQUAL_MEMORY("2", objects.activation.energy.mask, 1);
    TEST_ASSERT_EQUAL_MEMORY("2", objects.activation.demand.mask, 1);
    TEST_ASSERT_EQUAL_UINT8(ND_DISCONNECT_CONNECTED,
                            disconnect_view_of(&objects.disconnect).control_state);

    uint8_t buffer[16];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_DATA,
                                            &ND_OBIS_ACTIVE_TARIFF, 2, NULL,
                                            &out));
    TEST_ASSERT_EQUAL_UINT8(ND_AXDR_OCTET_STRING, buffer[0]);
    TEST_ASSERT_EQUAL_UINT8(1, buffer[1]);
    TEST_ASSERT_EQUAL_UINT8('2', buffer[2]);
}

static void test_load_control_and_mbus_targets(void)
{
    TEST_ASSERT_EQUAL_INT(ND_OK, execute_script(&ND_OBIS_SCRIPT_LOAD_MGMT, 1));
    TEST_ASSERT_EQUAL_UINT8(ND_DISCONNECT_READY_FOR_RECONNECTION,
                            disconnect_view_of(&objects.load_control_1).control_state);
    TEST_ASSERT_EQUAL_UINT8(ND_DISCONNECT_CONNECTED,
                            disconnect_view_of(&objects.disconnect).control_state);
    TEST_ASSERT_EQUAL_INT(
        ND_OK, execute_script(&ND_OBIS_SCRIPT_MBUS_DISCONNECT, 1));
    TEST_ASSERT_EQUAL_UINT8(ND_DISCONNECT_READY_FOR_RECONNECTION,
                            disconnect_view_of(&objects.mbus_disconnect[0]).control_state);
    TEST_ASSERT_EQUAL_INT(
        ND_OK, execute_script(&ND_OBIS_SCRIPT_MBUS_DISCONNECT, 2));
    TEST_ASSERT_EQUAL_UINT8(ND_DISCONNECT_CONNECTED,
                            disconnect_view_of(&objects.mbus_disconnect[0]).control_state);
}

static void test_function_control_and_push_targets(void)
{
    TEST_ASSERT_EQUAL_INT(
        ND_OK, execute_script(&ND_OBIS_SCRIPT_FUNCTION_CONTROL, 2));
    TEST_ASSERT_EQUAL_UINT8(0,
                            objects.functions.local.functions[0].enabled);
    TEST_ASSERT_EQUAL_UINT8(0,
                            objects.functions.local.functions[1].enabled);
    TEST_ASSERT_EQUAL_UINT8(1,
                            objects.functions.local.functions[2].enabled);
    nd_push_setup_at(objects.push.state, 1)->enabled = 1;
    TEST_ASSERT_EQUAL_INT(ND_OK, execute_script(&ND_OBIS_SCRIPT_PUSH, 1));
    TEST_ASSERT_EQUAL_UINT32(1, nd_push_setup_at(objects.push.state, 1)->pushes);
    TEST_ASSERT_EQUAL_UINT8(1, nd_push_setup_at(objects.push.state, 1)->has_confirmation);
}

static int build_script_set(uint8_t *buffer, size_t capacity)
{
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, capacity);
    nd_axdr_put_array_header(&out, 1);
    nd_axdr_put_structure_header(&out, 2);
    nd_axdr_put_tag(&out, ND_AXDR_LONG_UNSIGNED);
    nd_axdr_put_u16(&out, 5); /* new script id */
    nd_axdr_put_array_header(&out, 1);
    nd_axdr_put_structure_header(&out, 5);
    nd_axdr_put_tag(&out, ND_AXDR_ENUM);
    nd_axdr_put_u8(&out, 2); /* ACTION */
    nd_axdr_put_tag(&out, ND_AXDR_LONG_UNSIGNED);
    nd_axdr_put_u16(&out, ND_IC_DISCONNECT_CONTROL);
    nd_axdr_put_tag(&out, ND_AXDR_OCTET_STRING);
    nd_axdr_put_length(&out, 6);
    nd_axdr_put_octets(&out, (const uint8_t *)&ND_OBIS_DISCONNECT_CONTROL, 6);
    nd_axdr_put_tag(&out, ND_AXDR_LONG_UNSIGNED);
    nd_axdr_put_u16(&out, 1); /* remote_disconnect */
    nd_axdr_put_tag(&out, ND_AXDR_OCTET_STRING);
    nd_axdr_put_length(&out, 0);
    return nd_axdr_writer_ok(&out) ? (int)out.len : -1;
}

static void test_script_table_set(void)
{
    uint8_t payload[64];
    int length = build_script_set(payload, sizeof(payload));
    TEST_ASSERT_TRUE(length > 0);
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, payload, (size_t)length);
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_set(&objects, 16, ND_IC_SCRIPT_TABLE,
                                            &ND_OBIS_SCRIPT_DISCONNECT, 2,
                                            &in));

    uint8_t buffer[32];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&objects, 16, ND_IC_SCRIPT_TABLE,
                                            &ND_OBIS_SCRIPT_DISCONNECT, 2,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT8(ND_AXDR_ARRAY, buffer[0]);
    TEST_ASSERT_EQUAL_UINT8(1, buffer[1]); /* one script after SET */

    TEST_ASSERT_EQUAL_INT(ND_OK,
                          execute_script(&ND_OBIS_SCRIPT_DISCONNECT, 5));
    TEST_ASSERT_EQUAL_UINT8(ND_DISCONNECT_DISCONNECTED,
                            disconnect_view_of(&objects.disconnect).control_state);
    TEST_ASSERT_EQUAL_INT(ND_ERR_OPERATION_NOT_POSSIBLE,
                          execute_script(&ND_OBIS_SCRIPT_DISCONNECT, 1));
}

static void test_script_table_set_rejects_bad_payload(void)
{
    static const uint8_t broken[] = {ND_AXDR_ARRAY, 1, ND_AXDR_STRUCTURE, 2,
                                     ND_AXDR_LONG_UNSIGNED, 0, 9};
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, broken, sizeof(broken));
    TEST_ASSERT_EQUAL_INT(ND_ERR_TYPE_MISMATCH,
                          nd_cosem_port_set(&objects, 16, ND_IC_SCRIPT_TABLE,
                                            &ND_OBIS_SCRIPT_DISCONNECT, 2,
                                            &in));
    /* The predefined table is still in use. */
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          execute_script(&ND_OBIS_SCRIPT_DISCONNECT, 1));
    TEST_ASSERT_EQUAL_UINT8(ND_DISCONNECT_READY_FOR_RECONNECTION,
                            disconnect_view_of(&objects.disconnect).control_state);
}

static void test_script_table_set_persists(void)
{
    static uint8_t memory[8192];
    static nd_idis_objects_t restored;
    static nd_byte_store_t store;
    nd_byte_store_init(&store, memory, sizeof(memory));
    nd_idis_script_bind_store(&objects.scripts, nd_byte_store_port(&store), 0);

    uint8_t payload[64];
    int length = build_script_set(payload, sizeof(payload));
    TEST_ASSERT_TRUE(length > 0);
    nd_axdr_reader_t in;
    nd_axdr_reader_init(&in, payload, (size_t)length);
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_set(&objects, 16, ND_IC_SCRIPT_TABLE,
                                            &ND_OBIS_SCRIPT_DISCONNECT, 2,
                                            &in));

    restored = (nd_idis_objects_t){0};
    nd_disconnect_init(nd_disconnect_snapshot_of(&restored.disconnect), 2, NULL);
    nd_idis_script_init(&restored.scripts);
    void *restored_port = &restored;
    nd_idis_script_bind_port(&restored.scripts, restored_port);
    TEST_ASSERT_EQUAL_INT(0, nd_idis_script_load(
                                 &restored.scripts, nd_byte_store_port(&store),
                                 0));

    uint8_t buffer[32];
    nd_axdr_writer_t out;
    nd_axdr_writer_init(&out, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_get(&restored, 16, ND_IC_SCRIPT_TABLE,
                                            &ND_OBIS_SCRIPT_DISCONNECT, 2,
                                            NULL, &out));
    TEST_ASSERT_EQUAL_UINT8(1, buffer[1]); /* one persisted script */

    uint8_t id[3] = {ND_AXDR_LONG_UNSIGNED, 0, 5};
    nd_axdr_reader_init(&in, id, sizeof(id));
    TEST_ASSERT_EQUAL_INT(ND_OK,
                          nd_cosem_port_action(&restored, 16,
                                               ND_IC_SCRIPT_TABLE,
                                               &ND_OBIS_SCRIPT_DISCONNECT, 1,
                                               &in, NULL));
    TEST_ASSERT_EQUAL_UINT8(ND_DISCONNECT_DISCONNECTED,
                            disconnect_view_of(&restored.disconnect).control_state);
}

static void test_script_table_load_rejects_corrupt_record(void)
{
    static uint8_t memory[8192];
    static nd_byte_store_t store;
    nd_byte_store_init(&store, memory, sizeof(memory));
    TEST_ASSERT_EQUAL_INT(0, nd_idis_script_save(
                                 &objects.scripts, nd_byte_store_port(&store),
                                 0));
    memory[0] ^= 0xFF; /* corrupt the magic */
    nd_script_state_t loaded;
    nd_idis_script_init(&loaded);
    TEST_ASSERT_EQUAL_INT(-1, nd_idis_script_load(
                                  &loaded, nd_byte_store_port(&store), 0));
    TEST_ASSERT_EQUAL_UINT8(0, loaded.ram_valid[2]);
}

static int build_reentrant_script_set(uint8_t *buffer, size_t capacity)
{
    static const uint8_t param[] = { ND_AXDR_LONG_UNSIGNED, 0x00, 0x05 };
    nd_axdr_writer_t out;

    nd_axdr_writer_init(&out, buffer, capacity);
    nd_axdr_put_array_header(&out, 1);
    nd_axdr_put_structure_header(&out, 2);
    nd_axdr_put_tag(&out, ND_AXDR_LONG_UNSIGNED);
    nd_axdr_put_u16(&out, 5); /* new script id */
    nd_axdr_put_array_header(&out, 1);
    nd_axdr_put_structure_header(&out, 5);
    nd_axdr_put_tag(&out, ND_AXDR_ENUM);
    nd_axdr_put_u8(&out, 2); /* ACTION */
    nd_axdr_put_tag(&out, ND_AXDR_LONG_UNSIGNED);
    nd_axdr_put_u16(&out, ND_IC_SCRIPT_TABLE); /* target the table itself */
    nd_axdr_put_tag(&out, ND_AXDR_OCTET_STRING);
    nd_axdr_put_length(&out, 6);
    nd_axdr_put_octets(&out, (const uint8_t *)&ND_OBIS_SCRIPT_DISCONNECT, 6);
    nd_axdr_put_tag(&out, ND_AXDR_LONG_UNSIGNED);
    nd_axdr_put_u16(&out, 1); /* script action method */
    nd_axdr_put_tag(&out, ND_AXDR_OCTET_STRING);
    nd_axdr_put_length(&out, sizeof(param));
    nd_axdr_put_octets(&out, param, sizeof(param));
    return nd_axdr_writer_ok(&out) ? (int)out.len : -1;
}

/* A script action that re-enters the script executor is rejected instead of
 * recursing without a depth bound; the guard clears afterwards. */
static void test_script_action_rejects_reentry(void)
{
    uint8_t payload[64];
    int length = build_reentrant_script_set(payload, sizeof(payload));
    nd_axdr_reader_t in;

    TEST_ASSERT_TRUE(length > 0);
    nd_axdr_reader_init(&in, payload, (size_t)length);
    TEST_ASSERT_EQUAL_INT(ND_OK, nd_cosem_port_set(
                                     &objects, 16, ND_IC_SCRIPT_TABLE,
                                     &ND_OBIS_SCRIPT_DISCONNECT, 2, &in));
    TEST_ASSERT_EQUAL_INT(ND_ERR_OPERATION_NOT_POSSIBLE,
                          execute_script(&ND_OBIS_SCRIPT_DISCONNECT, 5));
    TEST_ASSERT_EQUAL_INT(ND_ERR_OPERATION_NOT_POSSIBLE,
                          execute_script(&ND_OBIS_SCRIPT_DISCONNECT, 5));
}

static void test_generated_script_table_matches_frozen_golden(void)
{
    TEST_ASSERT_EQUAL_UINT32(10u, ND_IDIS_SCRIPT_GEN_TABLE_COUNT);
    TEST_ASSERT_EQUAL_UINT32(50u, ND_IDIS_SCRIPT_GEN_SCRIPT_COUNT);
    TEST_ASSERT_EQUAL_UINT32(54u, ND_IDIS_SCRIPT_GEN_ACTION_COUNT);
    TEST_ASSERT_EQUAL_UINT32(10u, sizeof(k_frozen_script_tables)
                                    / sizeof(k_frozen_script_tables[0]));
    TEST_ASSERT_EQUAL_UINT32(50u, sizeof(k_frozen_script_slots)
                                    / sizeof(k_frozen_script_slots[0]));
    TEST_ASSERT_EQUAL_UINT32(54u, sizeof(k_frozen_script_actions)
                                    / sizeof(k_frozen_script_actions[0]));
    uint32_t script_cursor = 0u;
    uint32_t action_cursor = 0u;
    for (uint32_t table_index = 0;
         table_index < ND_IDIS_SCRIPT_GEN_TABLE_COUNT; table_index++) {
        const nd_script_table_t *actual = &predefined_tables[table_index];
        const frozen_script_table_t *frozen =
            &k_frozen_script_tables[table_index];
        TEST_ASSERT_EQUAL_UINT8_ARRAY((const uint8_t *)&frozen->ln,
                                       (const uint8_t *)&actual->ln, 6);
        TEST_ASSERT_EQUAL_UINT8(frozen->script_count,
                                actual->script_count);
        TEST_ASSERT_EQUAL_UINT32(frozen->first_script, script_cursor);
        if (actual->script_count == 0u) {
            TEST_ASSERT_NULL(actual->scripts);
            continue;
        }
        TEST_ASSERT_NOT_NULL(actual->scripts);
        for (uint32_t script_index = 0;
             script_index < actual->script_count; script_index++) {
            const nd_script_t *actual_script =
                &actual->scripts[script_index];
            const frozen_script_slot_t *frozen_slot =
                &k_frozen_script_slots[script_cursor];
            TEST_ASSERT_EQUAL_UINT16(frozen_slot->id, actual_script->id);
            TEST_ASSERT_EQUAL_UINT8(frozen_slot->action_count,
                                    actual_script->action_count);
            TEST_ASSERT_EQUAL_UINT32(frozen_slot->first_action,
                                     action_cursor);
            TEST_ASSERT_NOT_NULL(actual_script->actions);
            for (uint32_t action_index = 0;
                 action_index < actual_script->action_count; action_index++) {
                const nd_script_action_t *actual_action =
                    &actual_script->actions[action_index];
                const nd_script_action_t *frozen_action =
                    &k_frozen_script_actions[action_cursor];
                TEST_ASSERT_EQUAL_UINT8(frozen_action->service_id,
                                        actual_action->service_id);
                TEST_ASSERT_EQUAL_UINT16(frozen_action->class_id,
                                         actual_action->class_id);
                TEST_ASSERT_EQUAL_UINT8_ARRAY(
                    (const uint8_t *)&frozen_action->ln,
                    (const uint8_t *)&actual_action->ln, 6);
                TEST_ASSERT_EQUAL_UINT8(frozen_action->member,
                                        actual_action->member);
                TEST_ASSERT_EQUAL_UINT8(frozen_action->param_len,
                                        actual_action->param_len);
                if (frozen_action->param_len > 0u) {
                    TEST_ASSERT_EQUAL_UINT8_ARRAY(frozen_action->param,
                                                   actual_action->param,
                                                   frozen_action->param_len);
                }
                action_cursor++;
            }
            script_cursor++;
        }
    }
    TEST_ASSERT_EQUAL_UINT32(50u, script_cursor);
    TEST_ASSERT_EQUAL_UINT32(54u, action_cursor);
}

static int script_obis_in_canonical_table(const nd_obis_t *ln)
{
    uint8_t raw[6];
    memcpy(raw, ln, sizeof(raw));
    return nd_idis_obis_supported(raw);
}

static int script_class_id_valid(uint16_t class_id)
{
    static const uint16_t valid[] = {
        ND_IC_DATA, ND_IC_REGISTER, ND_IC_EXTENDED_REGISTER,
        ND_IC_DEMAND_REGISTER, ND_IC_REGISTER_ACTIVATION,
        ND_IC_PROFILE_GENERIC, ND_IC_CLOCK, ND_IC_SCRIPT_TABLE,
        ND_IC_SPECIAL_DAYS, ND_IC_ASSOCIATION_LN, ND_IC_SAP_ASSIGNMENT,
        ND_IC_IMAGE_TRANSFER, ND_IC_IEC_LOCAL_PORT, ND_IC_IEC_HDLC_SETUP,
        ND_IC_MODEM_CONFIG, ND_IC_AUTO_ANSWER, ND_IC_AUTO_CONNECT,
        ND_IC_ACTIVITY_CALENDAR, ND_IC_REGISTER_MONITOR,
        ND_IC_SINGLE_ACTION, ND_IC_PUSH_SETUP, ND_IC_TCP_UDP_SETUP,
        ND_IC_IPV4_SETUP, ND_IC_MAC_SETUP, ND_IC_PPP_SETUP,
        ND_IC_GPRS_SETUP, ND_IC_GSM_DIAGNOSTIC, ND_IC_IPV6_SETUP,
        ND_IC_SECURITY_SETUP, ND_IC_G3_MAC_COUNTERS, ND_IC_G3_MAC_SETUP,
        ND_IC_G3_ADP_SETUP, ND_IC_NTP_SETUP, ND_IC_DISCONNECT_CONTROL,
        ND_IC_LIMITER, ND_IC_MBUS_CLIENT, ND_IC_MBUS_PORT_SETUP,
        ND_IC_FUNCTION_CONTROL,
    };
    for (size_t i = 0; i < sizeof(valid) / sizeof(valid[0]); i++) {
        if (valid[i] == class_id) {
            return 1;
        }
    }
    return 0;
}

static void test_generated_script_table_holds_invariants(void)
{
    TEST_ASSERT_TRUE(ND_IDIS_SCRIPT_GEN_TABLE_COUNT > 0u);
    TEST_ASSERT_TRUE(ND_IDIS_SCRIPT_GEN_TABLE_COUNT <= ND_SCRIPT_TABLE_MAX);
    TEST_ASSERT_EQUAL_UINT32(ND_IDIS_SCRIPT_GEN_TABLE_COUNT,
                             sizeof(predefined_tables)
                                 / sizeof(predefined_tables[0]));
    for (uint32_t t = 0; t < ND_IDIS_SCRIPT_GEN_TABLE_COUNT; t++) {
        const nd_script_table_t *table = &predefined_tables[t];
        TEST_ASSERT_TRUE(script_obis_in_canonical_table(&table->ln));
        for (uint32_t u = t + 1u; u < ND_IDIS_SCRIPT_GEN_TABLE_COUNT; u++) {
            TEST_ASSERT_FALSE(memcmp(&predefined_tables[t].ln,
                                     &predefined_tables[u].ln,
                                     sizeof(nd_obis_t)) == 0);
        }
        for (uint32_t s = 0; s < table->script_count; s++) {
            const nd_script_t *script = &table->scripts[s];
            TEST_ASSERT_TRUE(script->id >= 1u);
            TEST_ASSERT_TRUE(script->action_count >= 1u
                             && script->action_count
                                    <= ND_SCRIPT_RAM_ACTIONS);
            for (uint32_t p = s + 1u; p < table->script_count; p++) {
                TEST_ASSERT_TRUE(table->scripts[p].id != script->id);
            }
            for (uint32_t a = 0; a < script->action_count; a++) {
                const nd_script_action_t *action = &script->actions[a];
                TEST_ASSERT_TRUE(action->service_id >= 1u
                                 && action->service_id <= 2u);
                TEST_ASSERT_TRUE(script_class_id_valid(action->class_id));
                TEST_ASSERT_TRUE(script_obis_in_canonical_table(&action->ln));
                TEST_ASSERT_TRUE(action->member >= 1u);
                TEST_ASSERT_TRUE(action->param_len <= ND_SCRIPT_PARAM_MAX);
            }
        }
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_get_logical_name);
    RUN_TEST(test_get_scripts_structure);
    RUN_TEST(test_disconnect_scripts_change_state);
    RUN_TEST(test_unknown_script_and_empty_table);
    RUN_TEST(test_multiple_actions_per_script);
    RUN_TEST(test_load_control_and_mbus_targets);
    RUN_TEST(test_function_control_and_push_targets);
    RUN_TEST(test_script_table_set);
    RUN_TEST(test_script_table_set_rejects_bad_payload);
    RUN_TEST(test_script_table_set_persists);
    RUN_TEST(test_script_table_load_rejects_corrupt_record);
    RUN_TEST(test_script_action_rejects_reentry);
    RUN_TEST(test_generated_script_table_matches_frozen_golden);
    RUN_TEST(test_generated_script_table_holds_invariants);
    return UNITY_END();
}
