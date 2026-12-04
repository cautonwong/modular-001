#include "unity.h"

#include <string.h>

#include "targets/energy_control/bms_pcs_dualcore/core0/modbus_rtu.h"

static modbus_rtu_t codec;

void setUp(void)
{
    modbus_rtu_init(&codec);
}

void tearDown(void)
{
}

static void finish_crc(uint8_t *frame, uint32_t length)
{
    uint16_t crc = modbus_rtu_crc16(frame, length);
    frame[length] = (uint8_t)(crc & 0xFFu);
    frame[length + 1u] = (uint8_t)(crc >> 8);
}

static void test_crc16_known_vector(void)
{
    /* Modbus CRC of 01 03 00 00 00 01 is 0x0A84 (0x84 low, 0x0A high). */
    const uint8_t request[6] = {0x01u, 0x03u, 0x00u, 0x00u, 0x00u, 0x01u};
    TEST_ASSERT_EQUAL_HEX16(0x0A84u, modbus_rtu_crc16(request, 6u));
}

static void test_read_holding_register(void)
{
    uint8_t request[8] = {0x01u, 0x03u, 0x00u, 0x00u, 0x00u, 0x01u};
    uint8_t response[8];
    uint16_t crc;

    codec.registers[0] = 0x1234u;
    finish_crc(request, 6u);
    TEST_ASSERT_EQUAL_UINT32(7u, modbus_rtu_handle(&codec, request, response,
                                                  sizeof(response)));
    TEST_ASSERT_EQUAL_HEX8(0x01u, response[0]);
    TEST_ASSERT_EQUAL_HEX8(0x03u, response[1]);
    TEST_ASSERT_EQUAL_HEX8(0x02u, response[2]);
    TEST_ASSERT_EQUAL_HEX8(0x12u, response[3]);
    TEST_ASSERT_EQUAL_HEX8(0x34u, response[4]);
    crc = modbus_rtu_crc16(response, 5u);
    TEST_ASSERT_EQUAL_HEX8((uint8_t)(crc & 0xFFu), response[5]);
    TEST_ASSERT_EQUAL_HEX8((uint8_t)(crc >> 8), response[6]);
}

static void test_write_register_updates_policy_value(void)
{
    uint8_t request[8] = {0x01u, 0x10u, 0x00u, 0x00u, 0x07u, 0xD0u};
    uint8_t response[8];

    finish_crc(request, 6u);
    TEST_ASSERT_EQUAL_UINT32(8u, modbus_rtu_handle(&codec, request, response,
                                                  sizeof(response)));
    TEST_ASSERT_EQUAL_HEX16(2000u, codec.registers[0]);
    TEST_ASSERT_EQUAL_UINT8(0u, codec.last_write_register);
    TEST_ASSERT_EQUAL_HEX16(2000u, codec.last_write_value);
    TEST_ASSERT_EQUAL_UINT32(1u, codec.writes);
}

static void test_bad_crc_and_address_are_silent(void)
{
    uint8_t request[8] = {0x01u, 0x03u, 0x00u, 0x00u, 0x00u, 0x01u};
    uint8_t response[8];

    finish_crc(request, 6u);
    request[7] ^= 0xFFu;
    TEST_ASSERT_EQUAL_UINT32(0u, modbus_rtu_handle(&codec, request, response,
                                                  sizeof(response)));

    finish_crc(request, 6u);
    request[0] = 0x02u;
    finish_crc(request, 6u);
    TEST_ASSERT_EQUAL_UINT32(0u, modbus_rtu_handle(&codec, request, response,
                                                  sizeof(response)));
}

static void test_out_of_range_register_is_exception(void)
{
    uint8_t request[8] = {0x01u, 0x03u, 0x00u, 0x40u, 0x00u, 0x01u};
    uint8_t response[8];

    finish_crc(request, 6u);
    TEST_ASSERT_EQUAL_UINT32(5u, modbus_rtu_handle(&codec, request, response,
                                                  sizeof(response)));
    TEST_ASSERT_EQUAL_HEX8(0x83u, response[1]);
    TEST_ASSERT_EQUAL_HEX8(0x02u, response[2]);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_crc16_known_vector);
    RUN_TEST(test_read_holding_register);
    RUN_TEST(test_write_register_updates_policy_value);
    RUN_TEST(test_bad_crc_and_address_are_silent);
    RUN_TEST(test_out_of_range_register_is_exception);
    return UNITY_END();
}
