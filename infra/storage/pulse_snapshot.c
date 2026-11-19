#include "infra/storage/pulse_snapshot.h"

#include <stddef.h>

#include "domain/metering/pulse_lane.h"
#include "infra/storage/crc32.h"
#include "infra/storage/pulse_store_ops.h"

/* The legacy IDIS record magic, kept byte-compatible at the same offset. */
#define ND_PULSE_SNAPSHOT_MAGIC 0x454E4531u
#define ND_PULSE_SNAPSHOT_HEADER 4u
#define ND_PULSE_SNAPSHOT_CRC 4u

typedef struct nd_pulse_snapshot {
    nd_pulse_store_t port;
    const nd_block_ops_t *block;
    uint32_t offset;
    uint32_t blob_bytes;
} nd_pulse_snapshot_t;

_Static_assert(sizeof(nd_pulse_snapshot_t) <= ND_PULSE_SNAPSHOT_STORAGE_SIZE,
               "pulse snapshot storage too small");

static uint32_t load_u32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8)
         | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

static void store_u32(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
    bytes[2] = (uint8_t)(value >> 16);
    bytes[3] = (uint8_t)(value >> 24);
}

static nd_pulse_status_t snapshot_append(void *ctx, uint8_t lane)
{
    (void)ctx;
    return lane < ND_PULSE_LANES ? ND_PULSE_OK : ND_PULSE_ERROR;
}

static nd_pulse_status_t snapshot_replay(void *ctx, nd_pulse_replay_fn sink,
                                         void *sink_ctx)
{
    (void)ctx;
    (void)sink_ctx;
    return sink != NULL ? ND_PULSE_OK : ND_PULSE_ERROR;
}

static nd_pulse_status_t snapshot_base(void *ctx, uint8_t *buffer,
                                       size_t capacity, size_t *length)
{
    nd_pulse_snapshot_t *snapshot = ctx;
    uint8_t header[ND_PULSE_SNAPSHOT_HEADER];
    uint8_t tail[ND_PULSE_SNAPSHOT_CRC];
    uint32_t crc;

    if (snapshot == NULL || buffer == NULL || length == NULL) {
        return ND_PULSE_ERROR;
    }
    *length = 0;
    if (snapshot->blob_bytes > capacity) {
        *length = snapshot->blob_bytes;
        return ND_PULSE_FULL;
    }
    if (nd_block_read(snapshot->block, snapshot->offset, header,
                      sizeof(header)) != 0) {
        return ND_PULSE_ERROR;
    }
    if (load_u32(header) != ND_PULSE_SNAPSHOT_MAGIC) {
        return ND_PULSE_EMPTY;
    }
    if (nd_block_read(snapshot->block, snapshot->offset + ND_PULSE_SNAPSHOT_HEADER,
                      buffer, snapshot->blob_bytes) != 0) {
        return ND_PULSE_ERROR;
    }
    if (nd_block_read(snapshot->block,
                      snapshot->offset + ND_PULSE_SNAPSHOT_HEADER
                          + snapshot->blob_bytes,
                      tail, sizeof(tail)) != 0) {
        return ND_PULSE_ERROR;
    }
    crc = nd_crc32_update(ND_CRC32_INIT, header, sizeof(header));
    crc = nd_crc32_update(crc, buffer, snapshot->blob_bytes);
    if (nd_crc32_finish(crc) != load_u32(tail)) {
        return ND_PULSE_ERROR;
    }
    *length = snapshot->blob_bytes;
    return ND_PULSE_OK;
}

static nd_pulse_status_t snapshot_commit(void *ctx, const uint8_t *blob,
                                         size_t length)
{
    nd_pulse_snapshot_t *snapshot = ctx;
    uint8_t header[ND_PULSE_SNAPSHOT_HEADER];
    uint8_t tail[ND_PULSE_SNAPSHOT_CRC];
    uint32_t crc;

    if (snapshot == NULL || blob == NULL || length != snapshot->blob_bytes) {
        return ND_PULSE_ERROR;
    }
    store_u32(header, ND_PULSE_SNAPSHOT_MAGIC);
    crc = nd_crc32_update(ND_CRC32_INIT, header, sizeof(header));
    crc = nd_crc32_update(crc, blob, length);
    store_u32(tail, nd_crc32_finish(crc));
    if (nd_block_program(snapshot->block, snapshot->offset, header,
                         sizeof(header)) != 0
        || nd_block_program(snapshot->block,
                            snapshot->offset + ND_PULSE_SNAPSHOT_HEADER, blob,
                            length) != 0
        || nd_block_program(snapshot->block,
                            snapshot->offset + ND_PULSE_SNAPSHOT_HEADER
                                + snapshot->blob_bytes,
                            tail, sizeof(tail)) != 0) {
        return ND_PULSE_ERROR;
    }
    return ND_PULSE_OK;
}

static const nd_pulse_store_ops_t snapshot_ops = {
    .append = snapshot_append,
    .replay = snapshot_replay,
    .base = snapshot_base,
    .commit = snapshot_commit,
};

int nd_pulse_snapshot_init(nd_pulse_snapshot_storage_t *storage,
                           const nd_pulse_snapshot_config_t *config)
{
    nd_pulse_snapshot_t *snapshot = (nd_pulse_snapshot_t *)storage;
    uint32_t record_bytes;

    if (storage == NULL || config == NULL || config->block == NULL
        || config->block->read == NULL || config->block->program == NULL
        || config->blob_bytes == 0u) {
        return -1;
    }
    record_bytes = ND_PULSE_SNAPSHOT_HEADER + config->blob_bytes
                 + ND_PULSE_SNAPSHOT_CRC;
    if (config->offset > config->block->size
        || record_bytes > config->block->size - config->offset) {
        return -1;
    }
    snapshot->port.ops = &snapshot_ops;
    snapshot->port.ctx = snapshot;
    snapshot->block = config->block;
    snapshot->offset = config->offset;
    snapshot->blob_bytes = config->blob_bytes;
    return 0;
}

nd_pulse_store_t *nd_pulse_snapshot_port(nd_pulse_snapshot_storage_t *storage)
{
    nd_pulse_snapshot_t *snapshot = (nd_pulse_snapshot_t *)storage;

    return storage != NULL ? &snapshot->port : NULL;
}
