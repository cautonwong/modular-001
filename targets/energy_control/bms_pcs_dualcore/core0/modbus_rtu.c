#include "targets/energy_control/bms_pcs_dualcore/core0/modbus_rtu.h"

#include <string.h>

#define MODBUS_SLAVE_ADDRESS 1u
#define MODBUS_FC_READ_HOLDING 0x03u
#define MODBUS_FC_WRITE_MULTIPLE 0x10u
#define MODBUS_EXCEPTION_BYTES 5u

static void put_u16(uint8_t *target, uint16_t value)
{
    target[0] = (uint8_t)(value >> 8);
    target[1] = (uint8_t)(value & 0xFFu);
}

static uint16_t get_u16(const uint8_t *source)
{
    return (uint16_t)(((uint16_t)source[0] << 8) | source[1]);
}

uint16_t modbus_rtu_crc16(const uint8_t *data, uint32_t length)
{
    uint16_t crc = 0xFFFFu;
    uint32_t index;
    uint32_t bit;

    for (index = 0u; index < length; index++) {
        crc ^= data[index];
        for (bit = 0u; bit < 8u; bit++) {
            if ((crc & 1u) != 0u) {
                crc = (uint16_t)((crc >> 1) ^ 0xA001u);
            } else {
                crc = (uint16_t)(crc >> 1);
            }
        }
    }
    return crc;
}

void modbus_rtu_init(modbus_rtu_t *codec)
{
    memset(codec, 0, sizeof(*codec));
}

static void append_crc(uint8_t *frame, uint32_t length)
{
    uint16_t crc = modbus_rtu_crc16(frame, length);
    frame[length] = (uint8_t)(crc & 0xFFu);
    frame[length + 1u] = (uint8_t)(crc >> 8);
}

static uint32_t exception(uint8_t *response, uint32_t capacity,
                          uint8_t function, uint8_t reason)
{
    if (capacity < MODBUS_EXCEPTION_BYTES) {
        return 0u;
    }
    response[0] = MODBUS_SLAVE_ADDRESS;
    response[1] = (uint8_t)(function | 0x80u);
    response[2] = reason;
    append_crc(response, 3u);
    return MODBUS_EXCEPTION_BYTES;
}

uint32_t modbus_rtu_handle(modbus_rtu_t *codec,
                           const uint8_t request[MODBUS_RTU_REQUEST_BYTES],
                           uint8_t *response, uint32_t response_capacity)
{
    uint16_t expected_crc;
    uint16_t received_crc;
    uint16_t address;
    uint16_t value;

    if (codec == NULL || request == NULL || response == NULL) {
        return 0u;
    }
    if (request[0] != MODBUS_SLAVE_ADDRESS) {
        return 0u;
    }
    received_crc = (uint16_t)(request[6] | ((uint16_t)request[7] << 8));
    expected_crc = modbus_rtu_crc16(request, 6u);
    if (expected_crc != received_crc) {
        return 0u;
    }

    if (request[1] == MODBUS_FC_READ_HOLDING) {
        address = get_u16(&request[2]);
        if (address >= MODBUS_RTU_REGISTERS || get_u16(&request[4]) != 1u) {
            return exception(response, response_capacity, request[1], 0x02u);
        }
        if (response_capacity < 7u) {
            return 0u;
        }
        response[0] = MODBUS_SLAVE_ADDRESS;
        response[1] = MODBUS_FC_READ_HOLDING;
        response[2] = 2u;
        put_u16(&response[3], codec->registers[address]);
        append_crc(response, 5u);
        return 7u;
    }

    if (request[1] == MODBUS_FC_WRITE_MULTIPLE) {
        address = get_u16(&request[2]);
        value = get_u16(&request[4]);
        if (address >= MODBUS_RTU_REGISTERS) {
            return exception(response, response_capacity, request[1], 0x02u);
        }
        if (response_capacity < MODBUS_RTU_REQUEST_BYTES) {
            return 0u;
        }
        codec->registers[address] = value;
        codec->last_write_register = (uint8_t)address;
        codec->last_write_value = value;
        codec->writes++;
        memcpy(response, request, 6u);
        append_crc(response, 6u);
        return MODBUS_RTU_REQUEST_BYTES;
    }
    return exception(response, response_capacity, request[1], 0x01u);
}
