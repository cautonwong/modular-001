#include "components/protocol/modbus/include/nd_modbus.h"

#include <stddef.h>
#include <stdint.h>

#include "components/protocol/modbus/generated/bms_mb_mapping_gen.h"

#define ND_MODBUS_FC_READ_HOLDING  0x03u
#define ND_MODBUS_FC_READ_INPUT    0x04u
#define ND_MODBUS_FC_WRITE_SINGLE  0x06u
#define ND_MODBUS_FC_WRITE_MULTI   0x10u

#define ND_MODBUS_EXC_FUNCTION     0x01u
#define ND_MODBUS_EXC_ADDRESS      0x02u
#define ND_MODBUS_EXC_VALUE        0x03u
#define ND_MODBUS_EXC_SERVER       0x04u

#define ND_MODBUS_CRC_BYTES        2u
#define ND_MODBUS_MIN_ADU          4u
#define ND_MODBUS_READ_MAX_QTY     125u
#define ND_MODBUS_WRITE_MAX_QTY    123u
#define ND_MODBUS_EXCEPTION_BYTES  5u

/* Sticky-error cursors: a read or write past the end sets the error flag and
 * later operations are no-ops, so the handlers check once at the end. */
typedef struct {
    const uint8_t *data;
    size_t length;
    size_t position;
    uint8_t error;
} nd_modbus_reader_t;

typedef struct {
    uint8_t *data;
    size_t capacity;
    size_t length;
    uint8_t error;
} nd_modbus_writer_t;

static void reader_init(nd_modbus_reader_t *reader, const uint8_t *data,
                        size_t length)
{
    reader->data = data;
    reader->length = length;
    reader->position = 0u;
    reader->error = 0u;
}

static uint8_t reader_u8(nd_modbus_reader_t *reader)
{
    if (reader->error != 0u || reader->position >= reader->length) {
        reader->error = 1u;
        return 0u;
    }
    return reader->data[reader->position++];
}

static uint16_t reader_u16_be(nd_modbus_reader_t *reader)
{
    uint16_t high = reader_u8(reader);
    uint16_t low = reader_u8(reader);

    return (uint16_t)((high << 8) | low);
}

static void writer_init(nd_modbus_writer_t *writer, uint8_t *data,
                        size_t capacity)
{
    writer->data = data;
    writer->capacity = capacity;
    writer->length = 0u;
    writer->error = 0u;
}

static void writer_u8(nd_modbus_writer_t *writer, uint8_t value)
{
    if (writer->error != 0u || writer->length >= writer->capacity) {
        writer->error = 1u;
        return;
    }
    writer->data[writer->length] = value;
    writer->length++;
}

static void writer_u16_be(nd_modbus_writer_t *writer, uint16_t value)
{
    writer_u8(writer, (uint8_t)(value >> 8));
    writer_u8(writer, (uint8_t)(value & 0xffu));
}

uint16_t nd_modbus_crc16(const uint8_t *data, size_t length)
{
    uint16_t crc = 0xffffu;
    size_t index;
    unsigned bit;

    for (index = 0u; index < length; index++) {
        crc = (uint16_t)(crc ^ (uint16_t)data[index]);
        for (bit = 0u; bit < 8u; bit++) {
            if ((crc & 1u) != 0u) {
                crc = (uint16_t)((crc >> 1) ^ 0xa001u);
            } else {
                crc = (uint16_t)(crc >> 1);
            }
        }
    }
    return crc;
}

/* The generated proto key packs unit_id << 24 | fc << 16 | addr. */
static uint64_t schema_key(uint8_t unit_id, uint8_t function, uint16_t address)
{
    return ((uint64_t)unit_id << 24) | ((uint64_t)function << 16)
           | (uint64_t)address;
}

static const edge_point_map_entry_t *find_point(uint8_t unit_id,
                                                uint8_t function,
                                                uint16_t address)
{
    return bms_mb_find_by_proto_key(schema_key(unit_id, function, address));
}

/* A point declared for one write function is also reachable through the
 * other, so a schema needs only one entry per field. */
static const edge_point_map_entry_t *find_writable(uint8_t unit_id,
                                                   uint8_t function,
                                                   uint16_t address)
{
    const edge_point_map_entry_t *entry = find_point(unit_id, function,
                                                     address);

    if (entry == NULL) {
        entry = find_point(unit_id, ND_MODBUS_FC_WRITE_SINGLE, address);
    }
    if (entry == NULL) {
        entry = find_point(unit_id, ND_MODBUS_FC_WRITE_MULTI, address);
    }
    return entry;
}

static void append_crc(uint8_t *frame, size_t length)
{
    uint16_t crc = nd_modbus_crc16(frame, length);

    frame[length] = (uint8_t)(crc & 0xffu);
    frame[length + 1u] = (uint8_t)(crc >> 8);
}

static size_t exception_response(nd_modbus_t *server, uint8_t function,
                                 uint8_t code, uint8_t *response,
                                 size_t response_capacity)
{
    nd_modbus_writer_t writer;

    if (response_capacity < ND_MODBUS_EXCEPTION_BYTES) {
        return 0u;
    }
    server->last_exception = code;
    writer_init(&writer, response, response_capacity);
    writer_u8(&writer, server->unit_id);
    writer_u8(&writer, (uint8_t)(function | 0x80u));
    writer_u8(&writer, code);
    if (writer.error != 0u) {
        return 0u;
    }
    append_crc(response, writer.length);
    return writer.length + (size_t)ND_MODBUS_CRC_BYTES;
}

/* Resolve one register address. An exact point wins; otherwise the entry
 * whose [address, address + aux_param) span covers the address serves it
 * through the field offset. Requests may start inside a multi-register
 * field and may span several fields. */
static const edge_point_map_entry_t *find_covering(uint8_t unit_id,
                                                   uint8_t function,
                                                   uint16_t address,
                                                   uint16_t *offset)
{
    const edge_point_map_entry_t *entry = find_point(unit_id, function,
                                                     address);
    size_t index;

    if (entry != NULL) {
        *offset = 0u;
        return entry;
    }
    for (index = 0u; index < BMS_MB_POINT_COUNT; index++) {
        const edge_point_map_entry_t *candidate = &k_bms_mb_entries[index];
        uint16_t start = (uint16_t)(candidate->proto_key & 0xFFFFu);

        if ((uint8_t)((candidate->proto_key >> 16) & 0xFFu) != function
            || (uint8_t)((candidate->proto_key >> 24) & 0xFFu) != unit_id
            || start > address
            || (uint32_t)start + candidate->aux_param <= address) {
            continue;
        }
        *offset = (uint16_t)(address - start);
        return candidate;
    }
    return NULL;
}

static const edge_point_map_entry_t *resolve_block(uint8_t unit_id,
                                                   uint8_t function,
                                                   uint32_t address,
                                                   uint16_t *offset,
                                                   int writable)
{
    const edge_point_map_entry_t *entry;

    if (address > 0xFFFFu) {
        return NULL;
    }
    entry = find_covering(unit_id, function, (uint16_t)address, offset);
    if (entry == NULL && writable != 0) {
        entry = find_covering(unit_id, ND_MODBUS_FC_WRITE_SINGLE,
                              (uint16_t)address, offset);
    }
    if (entry == NULL && writable != 0) {
        entry = find_covering(unit_id, ND_MODBUS_FC_WRITE_MULTI,
                              (uint16_t)address, offset);
    }
    return entry;
}

static size_t handle_read(nd_modbus_t *server, uint8_t function,
                          const uint8_t *request, size_t request_len,
                          uint8_t *response, size_t response_capacity)
{
    nd_modbus_reader_t reader;
    nd_modbus_writer_t writer;
    uint16_t start;
    uint16_t quantity;
    uint16_t index;

    if (request_len != 8u) {
        return exception_response(server, function, ND_MODBUS_EXC_VALUE,
                                  response, response_capacity);
    }
    reader_init(&reader, &request[2], 4u);
    start = reader_u16_be(&reader);
    quantity = reader_u16_be(&reader);
    if (quantity < 1u || quantity > ND_MODBUS_READ_MAX_QTY) {
        return exception_response(server, function, ND_MODBUS_EXC_VALUE,
                                  response, response_capacity);
    }
    if (response_capacity < 5u + 2u * (size_t)quantity) {
        return 0u;
    }
    writer_init(&writer, response, response_capacity);
    writer_u8(&writer, server->unit_id);
    writer_u8(&writer, function);
    writer_u8(&writer, (uint8_t)(2u * quantity));
    for (index = 0u; index < quantity; index++) {
        const edge_point_map_entry_t *entry;
        uint16_t offset = 0u;
        uint16_t value = 0u;

        entry = resolve_block(server->unit_id, function,
                              (uint32_t)start + index, &offset, 0);
        if (entry == NULL || entry->access == EDGE_ACCESS_WO) {
            return exception_response(server, function, ND_MODBUS_EXC_ADDRESS,
                                      response, response_capacity);
        }
        if (server->fields.read == NULL
            || server->fields.read(server->fields.ctx, entry->handle, offset,
                                   &value) != 0) {
            return exception_response(server, function, ND_MODBUS_EXC_SERVER,
                                      response, response_capacity);
        }
        writer_u16_be(&writer, value);
    }
    if (writer.error != 0u) {
        return 0u;
    }
    append_crc(response, writer.length);
    return writer.length + (size_t)ND_MODBUS_CRC_BYTES;
}

static size_t handle_write_single(nd_modbus_t *server, uint8_t function,
                                  const uint8_t *request, size_t request_len,
                                  uint8_t *response, size_t response_capacity)
{
    nd_modbus_reader_t reader;
    nd_modbus_writer_t writer;
    const edge_point_map_entry_t *entry;
    uint16_t start;
    uint16_t value;

    if (request_len != 8u) {
        return exception_response(server, function, ND_MODBUS_EXC_VALUE,
                                  response, response_capacity);
    }
    reader_init(&reader, &request[2], 4u);
    start = reader_u16_be(&reader);
    value = reader_u16_be(&reader);
    entry = find_writable(server->unit_id, function, start);
    if (entry == NULL || entry->access == EDGE_ACCESS_RO) {
        return exception_response(server, function, ND_MODBUS_EXC_ADDRESS,
                                  response, response_capacity);
    }
    if (server->fields.write == NULL
        || server->fields.write(server->fields.ctx, entry->handle, 0u, value)
           != 0) {
        return exception_response(server, function, ND_MODBUS_EXC_SERVER,
                                  response, response_capacity);
    }
    if (response_capacity < 8u) {
        return 0u;
    }
    writer_init(&writer, response, response_capacity);
    writer_u8(&writer, server->unit_id);
    writer_u8(&writer, function);
    writer_u16_be(&writer, start);
    writer_u16_be(&writer, value);
    append_crc(response, writer.length);
    return writer.length + (size_t)ND_MODBUS_CRC_BYTES;
}

static size_t handle_write_multi(nd_modbus_t *server, uint8_t function,
                                 const uint8_t *request, size_t request_len,
                                 uint8_t *response, size_t response_capacity)
{
    nd_modbus_reader_t reader;
    nd_modbus_writer_t writer;
    uint16_t start;
    uint16_t quantity;
    uint8_t byte_count;
    uint16_t index;

    if (request_len < 9u) {
        return exception_response(server, function, ND_MODBUS_EXC_VALUE,
                                  response, response_capacity);
    }
    reader_init(&reader, &request[2], request_len - 4u);
    start = reader_u16_be(&reader);
    quantity = reader_u16_be(&reader);
    byte_count = reader_u8(&reader);
    if (quantity < 1u || quantity > ND_MODBUS_WRITE_MAX_QTY
        || byte_count != (uint8_t)(2u * quantity)
        || request_len != 9u + (size_t)byte_count) {
        return exception_response(server, function, ND_MODBUS_EXC_VALUE,
                                  response, response_capacity);
    }
    /* Validate the whole block before the first write: an address or access
     * exception must not leave a partially written block behind. */
    for (index = 0u; index < quantity; index++) {
        const edge_point_map_entry_t *entry;
        uint16_t offset = 0u;

        entry = resolve_block(server->unit_id, function,
                              (uint32_t)start + index, &offset, 1);
        if (entry == NULL || entry->access == EDGE_ACCESS_RO) {
            return exception_response(server, function,
                                      ND_MODBUS_EXC_ADDRESS, response,
                                      response_capacity);
        }
    }
    for (index = 0u; index < quantity; index++) {
        const edge_point_map_entry_t *entry;
        uint16_t offset = 0u;
        uint16_t value;

        entry = resolve_block(server->unit_id, function,
                              (uint32_t)start + index, &offset, 1);
        if (entry == NULL || entry->access == EDGE_ACCESS_RO) {
            return exception_response(server, function,
                                      ND_MODBUS_EXC_ADDRESS, response,
                                      response_capacity);
        }
        value = reader_u16_be(&reader);
        if (reader.error != 0u) {
            return exception_response(server, function, ND_MODBUS_EXC_VALUE,
                                      response, response_capacity);
        }
        if (server->fields.write == NULL
            || server->fields.write(server->fields.ctx, entry->handle, offset,
                                    value) != 0) {
            return exception_response(server, function, ND_MODBUS_EXC_SERVER,
                                      response, response_capacity);
        }
    }
    if (response_capacity < 8u) {
        return 0u;
    }
    writer_init(&writer, response, response_capacity);
    writer_u8(&writer, server->unit_id);
    writer_u8(&writer, function);
    writer_u16_be(&writer, start);
    writer_u16_be(&writer, quantity);
    append_crc(response, writer.length);
    return writer.length + (size_t)ND_MODBUS_CRC_BYTES;
}

typedef size_t (*nd_modbus_fc_handler_t)(
    nd_modbus_t *server, uint8_t function, const uint8_t *request,
    size_t request_len, uint8_t *response, size_t response_capacity);

typedef struct {
    uint8_t function;
    nd_modbus_fc_handler_t handler;
} nd_modbus_fc_desc_t;

static const nd_modbus_fc_desc_t s_fc_desc[] = {
    {ND_MODBUS_FC_READ_HOLDING, handle_read},
    {ND_MODBUS_FC_READ_INPUT, handle_read},
    {ND_MODBUS_FC_WRITE_SINGLE, handle_write_single},
    {ND_MODBUS_FC_WRITE_MULTI, handle_write_multi},
};

void nd_modbus_init(nd_modbus_t *server, uint8_t unit_id,
                    nd_modbus_field_port_t fields)
{
    if (server == NULL) {
        return;
    }
    server->fields = fields;
    server->unit_id = unit_id;
    server->last_exception = 0u;
}

size_t nd_modbus_handle(nd_modbus_t *server, const uint8_t *request,
                        size_t request_len, uint8_t *response,
                        size_t response_capacity)
{
    uint16_t received_crc;
    uint16_t expected_crc;
    size_t index;

    if (server == NULL || request == NULL || response == NULL) {
        return 0u;
    }
    if (request_len < ND_MODBUS_MIN_ADU || request_len > ND_MODBUS_MAX_ADU) {
        return 0u;
    }
    if (request[0] != server->unit_id) {
        return 0u;
    }
    received_crc = (uint16_t)((uint16_t)request[request_len - 2u]
                              | ((uint16_t)request[request_len - 1u] << 8));
    expected_crc = nd_modbus_crc16(request, request_len - 2u);
    if (received_crc != expected_crc) {
        return 0u;
    }
    for (index = 0u; index < sizeof(s_fc_desc) / sizeof(s_fc_desc[0]);
         index++) {
        if (s_fc_desc[index].function == request[1]) {
            return s_fc_desc[index].handler(server, request[1], request,
                                            request_len, response,
                                            response_capacity);
        }
    }
    return exception_response(server, request[1], ND_MODBUS_EXC_FUNCTION,
                              response, response_capacity);
}
