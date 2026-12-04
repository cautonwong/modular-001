#ifndef ND_TARGET_BMS_PCS_CORE0_MODBUS_RTU_H
#define ND_TARGET_BMS_PCS_CORE0_MODBUS_RTU_H

#include <stdint.h>

/* Minimal Modbus RTU slave: function 03 (read holding registers) and 16
 * (write multiple registers) with one register per transaction. The codec is
 * transport-free; the board UART seam feeds the eight request bytes. */

#define MODBUS_RTU_REQUEST_BYTES 8u
#define MODBUS_RTU_REGISTERS 16u

typedef struct {
    uint16_t registers[MODBUS_RTU_REGISTERS];
    uint8_t last_write_register;
    uint16_t last_write_value;
    uint32_t writes;
} modbus_rtu_t;

void modbus_rtu_init(modbus_rtu_t *codec);
uint16_t modbus_rtu_crc16(const uint8_t *data, uint32_t length);

/* Returns the response length (0 when the frame is ignored) and writes the
 * response into response[response_capacity]. */
uint32_t modbus_rtu_handle(modbus_rtu_t *codec,
                           const uint8_t request[MODBUS_RTU_REQUEST_BYTES],
                           uint8_t *response, uint32_t response_capacity);

#endif
