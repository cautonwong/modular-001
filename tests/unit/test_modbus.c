#include "unity.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/protocol/modbus/include/nd_modbus.h"
#include "components/protocol/modbus/generated/bms_mb_mapping_gen.h"

typedef struct {
    uint32_t last_field;
    uint16_t last_offset;
    uint16_t last_value;
    uint32_t writes;
} fake_regs_t;

static nd_modbus_t server;
static fake_regs_t fake;

static int fake_read(void *ctx, uint32_t field_id, uint16_t offset,
                     uint16_t *value)
{
    (void)ctx;
    *value = (uint16_t)(field_id + offset);
    return 0;
}

static int fake_write(void *ctx, uint32_t field_id, uint16_t offset,
                      uint16_t value)
{
    fake_regs_t *regs = ctx;

    regs->last_field = field_id;
    regs->last_offset = offset;
    regs->last_value = value;
    regs->writes++;
    return 0;
}

void setUp(void)
{
    nd_modbus_field_port_t port;

    port.read = fake_read;
    port.write = fake_write;
    port.ctx = &fake;
    memset(&fake, 0, sizeof(fake));
    nd_modbus_init(&server, 1u, port);
}

void tearDown(void)
{
}

static void finish_crc(uint8_t *frame, size_t length)
{
    uint16_t crc = nd_modbus_crc16(frame, length);

    frame[length] = (uint8_t)(crc & 0xffu);
    frame[length + 1u] = (uint8_t)(crc >> 8);
}

static size_t request16(uint8_t *frame, uint8_t function, uint16_t first,
                        uint16_t second)
{
    frame[0] = 0x01u;
    frame[1] = function;
    frame[2] = (uint8_t)(first >> 8);
    frame[3] = (uint8_t)(first & 0xffu);
    frame[4] = (uint8_t)(second >> 8);
    frame[5] = (uint8_t)(second & 0xffu);
    finish_crc(frame, 6u);
    return 8u;
}

static void test_crc16_known_vector(void)
{
    const uint8_t request[6] = {0x01u, 0x03u, 0x00u, 0x00u, 0x00u, 0x01u};

    TEST_ASSERT_EQUAL_HEX16(0x0A84u, nd_modbus_crc16(request, 6u));
}

static void test_read_holding_single(void)
{
    uint8_t request[8];
    uint8_t response[16];
    size_t length;

    length = request16(request, 0x03u, 0u, 1u);
    TEST_ASSERT_EQUAL_UINT32(7u, nd_modbus_handle(&server, request, length,
                                                  response,
                                                  sizeof(response)));
    TEST_ASSERT_EQUAL_HEX8(0x01u, response[0]);
    TEST_ASSERT_EQUAL_HEX8(0x03u, response[1]);
    TEST_ASSERT_EQUAL_HEX8(0x02u, response[2]);
    TEST_ASSERT_EQUAL_HEX16(1001u,
                            (uint16_t)((response[3] << 8) | response[4]));
    TEST_ASSERT_EQUAL_HEX16(nd_modbus_crc16(response, 5u),
                            (uint16_t)(response[5] | (response[6] << 8)));
}

static void test_read_holding_block_of_six(void)
{
    uint8_t request[8];
    uint8_t response[24];
    size_t length;

    length = request16(request, 0x03u, 0u, 6u);
    TEST_ASSERT_EQUAL_UINT32(17u, nd_modbus_handle(&server, request, length,
                                                   response,
                                                   sizeof(response)));
    TEST_ASSERT_EQUAL_HEX8(12u, response[2]);
    TEST_ASSERT_EQUAL_HEX16(1006u,
                            (uint16_t)((response[13] << 8) | response[14]));
}

static void test_read_input_register(void)
{
    uint8_t request[8];
    uint8_t response[8];
    size_t length;

    length = request16(request, 0x04u, 0u, 1u);
    TEST_ASSERT_EQUAL_UINT32(7u, nd_modbus_handle(&server, request, length,
                                                  response,
                                                  sizeof(response)));
    TEST_ASSERT_EQUAL_HEX8(0x04u, response[1]);
    TEST_ASSERT_EQUAL_HEX16(2001u,
                            (uint16_t)((response[3] << 8) | response[4]));
}

static void test_read_multi_register_field(void)
{
    uint8_t request[8];
    uint8_t response[16];
    size_t length;

    length = request16(request, 0x03u, 6u, 2u);
    TEST_ASSERT_EQUAL_UINT32(9u, nd_modbus_handle(&server, request, length,
                                                  response,
                                                  sizeof(response)));
    TEST_ASSERT_EQUAL_HEX8(4u, response[2]);
    TEST_ASSERT_EQUAL_HEX16(1007u,
                            (uint16_t)((response[3] << 8) | response[4]));
    TEST_ASSERT_EQUAL_HEX16(1008u,
                            (uint16_t)((response[5] << 8) | response[6]));
}

static void test_write_single_register(void)
{
    uint8_t request[8];
    uint8_t response[8];
    size_t length;

    length = request16(request, 0x06u, 10u, 1234u);
    TEST_ASSERT_EQUAL_UINT32(8u, nd_modbus_handle(&server, request, length,
                                                  response,
                                                  sizeof(response)));
    TEST_ASSERT_EQUAL_UINT32(3001u, fake.last_field);
    TEST_ASSERT_EQUAL_HEX16(1234u, fake.last_value);
    TEST_ASSERT_EQUAL_HEX8(0x06u, response[1]);
    TEST_ASSERT_EQUAL_HEX16(10u, (uint16_t)((response[2] << 8) | response[3]));
    TEST_ASSERT_EQUAL_HEX16(1234u,
                            (uint16_t)((response[4] << 8) | response[5]));
}

static void test_write_multiple_two_registers(void)
{
    uint8_t request[19];
    uint8_t response[8];
    size_t length;

    request[0] = 0x01u;
    request[1] = 0x10u;
    request[2] = 0x00u;
    request[3] = 0x14u;
    request[4] = 0x00u;
    request[5] = 0x02u;
    request[6] = 0x04u;
    request[7] = 0x00u;
    request[8] = 0x01u;
    request[9] = 0x00u;
    request[10] = 0x02u;
    finish_crc(request, 11u);
    length = 13u;
    TEST_ASSERT_EQUAL_UINT32(8u, nd_modbus_handle(&server, request, length,
                                                  response,
                                                  sizeof(response)));
    TEST_ASSERT_EQUAL_UINT32(2u, fake.writes);
    TEST_ASSERT_EQUAL_UINT32(4001u, fake.last_field);
    TEST_ASSERT_EQUAL_HEX16(1u, fake.last_offset);
    TEST_ASSERT_EQUAL_HEX16(2u, fake.last_value);
    TEST_ASSERT_EQUAL_HEX16(2u,
                            (uint16_t)((response[4] << 8) | response[5]));
}

static void test_write_multiple_setpoint_block(void)
{
    uint8_t request[13];
    uint8_t response[8];
    size_t length;

    request[0] = 0x01u;
    request[1] = 0x10u;
    request[2] = 0x00u;
    request[3] = 0x0Au;
    request[4] = 0x00u;
    request[5] = 0x02u;
    request[6] = 0x04u;
    request[7] = 0x86u;
    request[8] = 0x3Cu;
    request[9] = 0x00u;
    request[10] = 0x01u;
    finish_crc(request, 11u);
    length = 13u;
    TEST_ASSERT_EQUAL_UINT32(8u, nd_modbus_handle(&server, request, length,
                                                  response,
                                                  sizeof(response)));
    TEST_ASSERT_EQUAL_UINT32(2u, fake.writes);
    TEST_ASSERT_EQUAL_UINT32(3001u, fake.last_field);
    TEST_ASSERT_EQUAL_HEX16(1u, fake.last_value);
}

static void test_write_multiple_byte_count_mismatch(void)
{
    uint8_t request[13];
    uint8_t response[8];
    size_t length;

    request[0] = 0x01u;
    request[1] = 0x10u;
    request[2] = 0x00u;
    request[3] = 0x14u;
    request[4] = 0x00u;
    request[5] = 0x02u;
    request[6] = 0x02u;
    request[7] = 0x00u;
    request[8] = 0x01u;
    finish_crc(request, 9u);
    length = 11u;
    TEST_ASSERT_EQUAL_UINT32(5u, nd_modbus_handle(&server, request, length,
                                                  response,
                                                  sizeof(response)));
    TEST_ASSERT_EQUAL_HEX8(0x90u, response[1]);
    TEST_ASSERT_EQUAL_HEX8(0x03u, response[2]);
    TEST_ASSERT_EQUAL_UINT32(0u, fake.writes);
}

static void test_bad_crc_is_silent(void)
{
    uint8_t request[8];
    uint8_t response[8];
    size_t length;

    length = request16(request, 0x03u, 0u, 1u);
    request[7] ^= 0xffu;
    TEST_ASSERT_EQUAL_UINT32(0u, nd_modbus_handle(&server, request, length,
                                                  response,
                                                  sizeof(response)));
}

static void test_foreign_unit_is_silent(void)
{
    uint8_t request[8];
    uint8_t response[8];
    size_t length;

    length = request16(request, 0x03u, 0u, 1u);
    request[0] = 0x02u;
    finish_crc(request, 6u);
    TEST_ASSERT_EQUAL_UINT32(0u, nd_modbus_handle(&server, request, length,
                                                  response,
                                                  sizeof(response)));
}

static void test_unmapped_read_is_exception(void)
{
    uint8_t request[8];
    uint8_t response[8];
    size_t length;

    length = request16(request, 0x03u, 99u, 1u);
    TEST_ASSERT_EQUAL_UINT32(5u, nd_modbus_handle(&server, request, length,
                                                  response,
                                                  sizeof(response)));
    TEST_ASSERT_EQUAL_HEX8(0x83u, response[1]);
    TEST_ASSERT_EQUAL_HEX8(0x02u, response[2]);
    TEST_ASSERT_EQUAL_HEX8(0x02u, server.last_exception);
}

static void test_write_read_only_field_is_exception(void)
{
    uint8_t request[8];
    uint8_t response[8];
    size_t length;

    length = request16(request, 0x06u, 0u, 5u);
    TEST_ASSERT_EQUAL_UINT32(5u, nd_modbus_handle(&server, request, length,
                                                  response,
                                                  sizeof(response)));
    TEST_ASSERT_EQUAL_HEX8(0x86u, response[1]);
    TEST_ASSERT_EQUAL_HEX8(0x02u, response[2]);
    TEST_ASSERT_EQUAL_UINT32(0u, fake.writes);
}

static void test_read_block_spans_single_and_multi_register_fields(void)
{
    uint8_t request[8];
    uint8_t response[16];
    size_t length;

    length = request16(request, 0x03u, 5u, 3u);
    TEST_ASSERT_EQUAL_UINT32(11u, nd_modbus_handle(&server, request, length,
                                                   response,
                                                   sizeof(response)));
    TEST_ASSERT_EQUAL_HEX8(0x03u, response[1]);
    TEST_ASSERT_EQUAL_HEX8(6u, response[2]);
    TEST_ASSERT_EQUAL_HEX16(1006u,
                            (uint16_t)((response[3] << 8) | response[4]));
    TEST_ASSERT_EQUAL_HEX16(1007u,
                            (uint16_t)((response[5] << 8) | response[6]));
    TEST_ASSERT_EQUAL_HEX16(1008u,
                            (uint16_t)((response[7] << 8) | response[8]));
}

static void test_write_multiple_is_atomic_on_address_exception(void)
{
    uint8_t request[21];
    uint8_t response[8];
    size_t length;

    request[0] = 0x01u;
    request[1] = 0x10u;
    request[2] = 0x00u;
    request[3] = 0x0Au; /* 3001..3003 are writable; 0x000E is unmapped. */
    request[4] = 0x00u;
    request[5] = 0x05u;
    request[6] = 0x0Au;
    request[7] = 0x11u;
    request[8] = 0x11u;
    request[9] = 0x22u;
    request[10] = 0x22u;
    request[11] = 0x33u;
    request[12] = 0x33u;
    request[13] = 0x44u;
    request[14] = 0x44u;
    request[15] = 0x55u;
    request[16] = 0x55u;
    finish_crc(request, 17u);
    length = 19u;
    TEST_ASSERT_EQUAL_UINT32(5u, nd_modbus_handle(&server, request, length,
                                                  response,
                                                  sizeof(response)));
    TEST_ASSERT_EQUAL_HEX8(0x90u, response[1]);
    TEST_ASSERT_EQUAL_HEX8(0x02u, response[2]);
    TEST_ASSERT_EQUAL_UINT32(0u, fake.writes);
}

static void test_unsupported_function_is_exception(void)
{
    uint8_t request[8];
    uint8_t response[8];
    size_t length;

    length = request16(request, 0x01u, 0u, 1u);
    TEST_ASSERT_EQUAL_UINT32(5u, nd_modbus_handle(&server, request, length,
                                                  response,
                                                  sizeof(response)));
    TEST_ASSERT_EQUAL_HEX8(0x81u, response[1]);
    TEST_ASSERT_EQUAL_HEX8(0x01u, response[2]);
}

static void test_small_response_capacity_is_silent(void)
{
    uint8_t request[8];
    uint8_t response[8];
    size_t length;

    length = request16(request, 0x03u, 0u, 6u);
    TEST_ASSERT_EQUAL_UINT32(0u, nd_modbus_handle(&server, request, length,
                                                  response,
                                                  sizeof(response)));
}

static void test_generated_bms_mapping_tables_are_sorted_and_unique(void)
{
    size_t i;

    TEST_ASSERT_EQUAL_UINT32(16u, BMS_MB_POINT_COUNT);
    for (i = 1; i < BMS_MB_POINT_COUNT; i++) {
        TEST_ASSERT_TRUE(k_bms_mb_proto_keys[i - 1u]
                         < k_bms_mb_proto_keys[i]);
        TEST_ASSERT_TRUE(k_bms_mb_handles[i - 1u] < k_bms_mb_handles[i]);
    }
    for (i = 0; i < BMS_MB_POINT_COUNT; i++) {
        TEST_ASSERT_EQUAL_UINT64(k_bms_mb_proto_keys[i],
                                 k_bms_mb_entries[i].proto_key);
        TEST_ASSERT_EQUAL_UINT32(k_bms_mb_handles[i],
                                 k_bms_mb_entries[i].handle);
        TEST_ASSERT_EQUAL_UINT16((uint16_t)i, k_bms_mb_handle_to_idx[i]);
        if (k_bms_mb_handles[i] == 3001u) {
            TEST_ASSERT_EQUAL_UINT32(2u, k_bms_mb_entries[i].aux_param);
        }
        TEST_ASSERT_TRUE(bms_mb_find_by_proto_key(k_bms_mb_proto_keys[i])
                         == &k_bms_mb_entries[i]);
        TEST_ASSERT_TRUE(bms_mb_find_by_handle(k_bms_mb_handles[i])
                         == &k_bms_mb_entries[i]);
    }
    TEST_ASSERT_NULL(bms_mb_find_by_proto_key(UINT64_C(0xDEADBEEF)));
    TEST_ASSERT_NULL(bms_mb_find_by_handle(0xDEADBEEFu));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_crc16_known_vector);
    RUN_TEST(test_read_holding_single);
    RUN_TEST(test_read_holding_block_of_six);
    RUN_TEST(test_read_input_register);
    RUN_TEST(test_read_multi_register_field);
    RUN_TEST(test_read_block_spans_single_and_multi_register_fields);
    RUN_TEST(test_write_single_register);
    RUN_TEST(test_write_multiple_two_registers);
    RUN_TEST(test_write_multiple_setpoint_block);
    RUN_TEST(test_write_multiple_byte_count_mismatch);
    RUN_TEST(test_write_multiple_is_atomic_on_address_exception);
    RUN_TEST(test_bad_crc_is_silent);
    RUN_TEST(test_foreign_unit_is_silent);
    RUN_TEST(test_unmapped_read_is_exception);
    RUN_TEST(test_write_read_only_field_is_exception);
    RUN_TEST(test_unsupported_function_is_exception);
    RUN_TEST(test_small_response_capacity_is_silent);
    RUN_TEST(test_generated_bms_mapping_tables_are_sorted_and_unique);
    return UNITY_END();
}
