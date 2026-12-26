#include "components/storage/memory/blobstore.h"

#include <string.h>

#define ND_BLOBSTORE_MAX_PAYLOAD 0xFFFDu

static int blob_range_ok(uint32_t offset, size_t length)
{
    return length <= ND_BLOBSTORE_MAX_PAYLOAD && offset <= 0xFFFF0000u;
}

uint16_t nd_blobstore_crc16(uint16_t crc, const uint8_t *data, size_t length)
{
    if (data == NULL) {
        return crc;
    }
    while (length != 0u) {
        crc ^= (uint16_t)((uint32_t)*data++ << 8);
        for (uint8_t bit = 0; bit < 8u; bit++) {
            uint16_t shifted =
                (uint16_t)((((uint32_t)crc << 1) & 0xFFFFu));
            crc = (crc & 0x8000u) != 0u
                ? (uint16_t)(shifted ^ 0x1021u)
                : shifted;
        }
        length--;
    }
    return crc;
}

static int read_tail_crc(const nd_store_t *store, uint32_t offset,
                         size_t length, uint16_t *crc)
{
    uint8_t tail[ND_BLOBSTORE_CRC_BYTES];

    if (nd_store_read(store, offset + (uint32_t)length, tail,
                      sizeof(tail)) != 0) {
        return -1;
    }
    *crc = (uint16_t)(((uint16_t)tail[0] << 8) | tail[1]);
    return 0;
}

static int write_tail_crc(nd_store_t *store, uint32_t offset, size_t length,
                          uint16_t crc)
{
    uint8_t tail[ND_BLOBSTORE_CRC_BYTES] = {
        (uint8_t)(crc >> 8),
        (uint8_t)crc,
    };

    return nd_store_write(store, offset + (uint32_t)length, tail,
                          sizeof(tail));
}

int nd_blobstore_save(nd_store_t *store, uint32_t offset,
                      const uint8_t *payload, size_t length)
{
    uint16_t crc;

    if (store == NULL || payload == NULL || length == 0u
        || !blob_range_ok(offset, length)) {
        return -1;
    }
    crc = nd_blobstore_crc16(ND_BLOBSTORE_CRC16_INIT, payload, length);
    if (nd_store_write(store, offset, payload, length) != 0) {
        return -1;
    }
    return write_tail_crc(store, offset, length, crc);
}

int nd_blobstore_load(const nd_store_t *store, uint32_t offset,
                      uint8_t *payload, size_t length,
                      nd_blobstore_validator_t validate, void *ctx)
{
    uint16_t crc;
    uint16_t stored;

    if (store == NULL || payload == NULL || length == 0u
        || !blob_range_ok(offset, length)
        || nd_store_read(store, offset, payload, length) != 0
        || read_tail_crc(store, offset, length, &stored) != 0) {
        return -1;
    }
    crc = nd_blobstore_crc16(ND_BLOBSTORE_CRC16_INIT, payload, length);
    if (crc != stored) {
        return -1;
    }
    if (validate != NULL && validate(payload, length, ctx) != 0) {
        return -1;
    }
    return 0;
}

int nd_blobstore_verify_prefix(const nd_store_t *store, uint32_t offset,
                               size_t length)
{
    uint8_t chunk[16];
    uint16_t crc = ND_BLOBSTORE_CRC16_INIT;
    uint16_t stored;
    size_t done = 0u;

    if (store == NULL || length == 0u || !blob_range_ok(offset, length)) {
        return -1;
    }
    while (done < length) {
        size_t part = length - done;
        if (part > sizeof(chunk)) {
            part = sizeof(chunk);
        }
        if (nd_store_read(store, offset + (uint32_t)done, chunk, part) != 0) {
            return -1;
        }
        crc = nd_blobstore_crc16(crc, chunk, part);
        done += part;
    }
    if (read_tail_crc(store, offset, length, &stored) != 0) {
        return -1;
    }
    return crc == stored ? 0 : -1;
}

int nd_blobstore_writer_write(nd_blobstore_writer_t *writer, const void *data,
                              size_t length)
{
    if (writer == NULL || writer->store == NULL
        || (data == NULL && length != 0u)
        || !blob_range_ok(writer->offset, (size_t)writer->written + length)
        || nd_store_write(writer->store,
                          writer->offset + writer->written,
                          (const uint8_t *)data, length) != 0) {
        return -1;
    }
    writer->crc = nd_blobstore_crc16(writer->crc,
                                     (const uint8_t *)data, length);
    writer->written += (uint32_t)length;
    return 0;
}

int nd_blobstore_writer_finish(nd_blobstore_writer_t *writer)
{
    if (writer == NULL || writer->store == NULL || writer->written == 0u) {
        return -1;
    }
    return write_tail_crc(writer->store, writer->offset, writer->written,
                          writer->crc);
}
