#include "components/protocol/modbus/include/nd_modbus.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* The fuzzer repairs the frame CRC so mutations reach the function-code
 * parsers instead of dying at the checksum gate. The bad-CRC silence path is
 * covered by tests/unit/test_modbus.c. */

typedef struct {
    uint32_t writes;
} fake_regs_t;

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

    (void)field_id;
    (void)offset;
    (void)value;
    regs->writes++;
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    nd_modbus_t server;
    nd_modbus_field_port_t port;
    fake_regs_t fake = {0u};
    uint8_t frame[ND_MODBUS_MAX_ADU];
    uint8_t response[ND_MODBUS_MAX_ADU];
    size_t length;
    uint16_t crc;

    if (size < 4u) {
        return 0;
    }
    length = size < sizeof(frame) ? size : sizeof(frame);
    memcpy(frame, data, length);
    frame[0] = 1u;
    crc = nd_modbus_crc16(frame, length - 2u);
    frame[length - 2u] = (uint8_t)(crc & 0xffu);
    frame[length - 1u] = (uint8_t)(crc >> 8);

    port.read = fake_read;
    port.write = fake_write;
    port.ctx = &fake;
    nd_modbus_init(&server, 1u, port);
    (void)nd_modbus_handle(&server, frame, length, response, sizeof(response));
    return 0;
}
