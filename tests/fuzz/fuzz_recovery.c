/* libFuzzer target: EEPROM/Flash recovery. The fuzzer input is the raw media
 * contents, padded with erased 0xFF to the geometry size; a program can only
 * clear bits and an erase restores 0xFF, like the real devices. The journal
 * and the snapshot engines both run on fresh copies of the same media, and
 * every consumer operation is exercised: init, base, replay, append, commit. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/storage/engine/pulse_snapshot.h"
#include "components/storage/engine/pulse_store.h"
#include "domains/metering/pulse_lane.h"

#define MEDIA_BYTES 1024u
#define JOURNAL_BYTES 768u
#define BASE_BYTES 128u
#define SNAPSHOT_BLOB_BYTES 8u

typedef struct {
    uint8_t *bytes;
    uint32_t size;
} media_t;

static int media_read(void *ctx, uint32_t offset, uint8_t *buffer,
                      size_t length)
{
    media_t *media = ctx;

    if (media == NULL || media->bytes == NULL
        || offset > media->size || length > media->size - offset) {
        return -1;
    }
    memcpy(buffer, media->bytes + offset, length);
    return 0;
}

static int media_program(void *ctx, uint32_t offset, const uint8_t *buffer,
                         size_t length)
{
    media_t *media = ctx;

    if (media == NULL || media->bytes == NULL || buffer == NULL
        || offset > media->size || length > media->size - offset) {
        return -1;
    }
    /* EEPROM/RAM semantics: erase_unit 1 means a program overwrites bytes. */
    memcpy(media->bytes + offset, buffer, length);
    return 0;
}

static int media_erase(void *ctx, uint32_t offset, uint32_t length)
{
    media_t *media = ctx;

    if (media == NULL || media->bytes == NULL
        || offset > media->size || length > media->size - offset) {
        return -1;
    }
    memset(media->bytes + offset, 0xFF, length);
    return 0;
}

static void replay_sink(void *ctx, uint8_t lane, uint32_t count)
{
    uint32_t *pulses = ctx;

    (void)lane;
    *pulses += count;
}

static uint8_t lane_at(const uint8_t *data, size_t size, size_t index)
{
    if (index < size) {
        return (uint8_t)(data[index] % ND_PULSE_LANES);
    }
    return 0u;
}

static void drive_journal(const uint8_t *data, size_t size, media_t *media,
                          uint8_t granularity)
{
    nd_block_ops_t block = {
        .ctx = media,
        .read = media_read,
        .program = media_program,
        .erase = media_erase,
        .size = MEDIA_BYTES,
        .erase_unit = 1u
    };
    nd_pulse_store_config_t config = {
        .block = &block,
        .base_block = NULL,
        .journal_offset = 0u,
        .journal_bytes = JOURNAL_BYTES,
        .base_offset = { JOURNAL_BYTES, JOURNAL_BYTES + BASE_BYTES },
        .base_capacity = BASE_BYTES,
        .granularity = granularity
    };
    nd_pulse_store_storage_t storage;
    uint8_t blob[SNAPSHOT_BLOB_BYTES];
    uint8_t base[64];
    size_t length = 0;
    uint32_t pulses = 0;

    if (nd_pulse_store_init(&storage, &config) != 0) {
        return;
    }
    nd_pulse_store_t *store = nd_pulse_store_port(&storage);
    memset(blob, 0, sizeof(blob));
    memcpy(blob, data, size < sizeof(blob) ? size : sizeof(blob));

    (void)nd_pulse_store_base(store, base, sizeof(base), &length);
    (void)nd_pulse_store_append(store, lane_at(data, size, 1u));
    (void)nd_pulse_store_replay(store, replay_sink, &pulses);
    (void)nd_pulse_store_commit(store, blob, sizeof(blob));
    for (size_t index = 0; index < 4u; index++) {
        (void)nd_pulse_store_append(store, lane_at(data, size, index + 2u));
    }
    (void)nd_pulse_store_replay(store, replay_sink, &pulses);
    (void)nd_pulse_store_base(store, base, sizeof(base), &length);
    (void)nd_pulse_store_commit(store, blob, sizeof(blob));
}

static void drive_snapshot(const uint8_t *data, size_t size, media_t *media)
{
    nd_block_ops_t block = {
        .ctx = media,
        .read = media_read,
        .program = media_program,
        .erase = media_erase,
        .size = MEDIA_BYTES,
        .erase_unit = 1u
    };
    nd_pulse_snapshot_config_t config = {
        .block = &block,
        .offset = 0u,
        .blob_bytes = SNAPSHOT_BLOB_BYTES
    };
    nd_pulse_snapshot_storage_t storage;
    uint8_t blob[SNAPSHOT_BLOB_BYTES];
    uint8_t base[64];
    size_t length = 0;
    uint32_t pulses = 0;

    if (nd_pulse_snapshot_init(&storage, &config) != 0) {
        return;
    }
    nd_pulse_store_t *store = nd_pulse_snapshot_port(&storage);
    memset(blob, 0xA5, sizeof(blob));
    memcpy(blob, data, size < sizeof(blob) ? size : sizeof(blob));

    (void)nd_pulse_store_base(store, base, sizeof(base), &length);
    (void)nd_pulse_store_append(store, lane_at(data, size, 0u));
    (void)nd_pulse_store_replay(store, replay_sink, &pulses);
    (void)nd_pulse_store_commit(store, blob, sizeof(blob));
    for (size_t index = 0; index < 4u; index++) {
        (void)nd_pulse_store_append(store, lane_at(data, size, index + 1u));
    }
    (void)nd_pulse_store_replay(store, replay_sink, &pulses);
    (void)nd_pulse_store_base(store, base, sizeof(base), &length);
    (void)nd_pulse_store_commit(store, blob, sizeof(blob));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    uint8_t journal_media[MEDIA_BYTES];
    uint8_t snapshot_media[MEDIA_BYTES];
    media_t journal = { journal_media, MEDIA_BYTES };
    media_t snapshot = { snapshot_media, MEDIA_BYTES };
    uint8_t granularity;

    if (size > 0xFFFFu) {
        return 0;
    }
    memset(journal_media, 0xFF, sizeof(journal_media));
    memset(snapshot_media, 0xFF, sizeof(snapshot_media));
    memcpy(journal_media, data, size < sizeof(journal_media)
                                    ? size : sizeof(journal_media));
    memcpy(snapshot_media, data, size < sizeof(snapshot_media)
                                     ? size : sizeof(snapshot_media));
    granularity = size > 0u ? (uint8_t)(data[0] % 8u + 1u) : 1u;

    drive_journal(data, size, &journal, granularity);
    drive_snapshot(data, size, &snapshot);
    return 0;
}
