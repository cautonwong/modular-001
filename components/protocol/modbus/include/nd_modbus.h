#ifndef ND_PROTOCOL_MODBUS_INCLUDE_ND_MODBUS_H
#define ND_PROTOCOL_MODBUS_INCLUDE_ND_MODBUS_H

#include <stddef.h>
#include <stdint.h>

/* Modbus RTU server for the schema-generated register map. The component is
 * transport-free, heap-free and has no writable globals: the composition
 * root owns the nd_modbus_t and implements the field port. Function codes
 * 0x03 and 0x04 read 1..N registers, 0x06 writes one register and 0x10
 * writes a variable-length block; every frame carries one CRC-16/Modbus. */

#define ND_MODBUS_MAX_ADU 256u

/* Consumer-defined register file. field_id is the schema handle of a mapped
 * point; offset selects a 16-bit word inside a multi-register field. Both
 * return 0 on success. */
typedef struct {
    int (*read)(void *ctx, uint32_t field_id, uint16_t offset,
                uint16_t *value);
    int (*write)(void *ctx, uint32_t field_id, uint16_t offset,
                 uint16_t value);
    void *ctx;
} nd_modbus_field_port_t;

typedef struct {
    nd_modbus_field_port_t fields;
    uint8_t unit_id;
    uint8_t last_exception; /* most recent exception code, 0 after init */
} nd_modbus_t;

/* caller-owned state; no allocation. */
void nd_modbus_init(nd_modbus_t *server, uint8_t unit_id,
                    nd_modbus_field_port_t fields);

/* Serve one RTU request. Returns the response length in bytes, or 0 when the
 * frame must be ignored (foreign unit, bad CRC, short or oversized frame). */
size_t nd_modbus_handle(nd_modbus_t *server, const uint8_t *request,
                        size_t request_len, uint8_t *response,
                        size_t response_capacity);

uint16_t nd_modbus_crc16(const uint8_t *data, size_t length);

#endif
