#include "unity.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/protocol/modbus/include/nd_modbus.h"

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
    request[7] = 0x00u;
    request[8] = 0x64u;
    request[9] = 0x00u;
    request[10] = 0x32u;
    finish_crc(request, 11u);
    length = 13u;
    TEST_ASSERT_EQUAL_UINT32(8u, nd_modbus_handle(&server, request, length,
                                                  response,
                                                  sizeof(response)));
    TEST_ASSERT_EQUAL_UINT32(2u, fake.writes);
    TEST_ASSERT_EQUAL_UINT32(3002u, fake.last_field);
    TEST_ASSERT_EQUAL_HEX16(50u, fake.last_value);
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
    uint8_t request[19];
    uint8_t response[8];
    size_t length;

    request[0] = 0x01u;
    request[1] = 0x10u;
    request[2] = 0x00u;
    request[3] = 0x0Au; /* 3001..3003 are writable; 0x000D is unmapped. */
    request[4] = 0x00u;
    request[5] = 0x04u;
    request[6] = 0x08u;
    request[7] = 0x11u;
    request[8] = 0x11u;
    request[9] = 0x22u;
    request[10] = 0x22u;
    request[11] = 0x33u;
    request[12] = 0x33u;
    request[13] = 0x44u;
    request[14] = 0x44u;
    finish_crc(request, 15u);
    length = 17u;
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
    return UNITY_END();
}
