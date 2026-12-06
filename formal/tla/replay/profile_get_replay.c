/* Trace conformance adapter for formal/tla/replay/ProfileGetTrace.tla.
 * Drives the real nd_profile_store.c ring and the nd_ic_profile_generic.c
 * two-pass cursor against the TLC state sequence. The trace comes from
 * replay.py; this file never decides a verdict.
 *
 * Store geometry mirrors ProfileGetTrace.cfg: Capacity=2 32-byte slots in
 * 64-byte sectors (SectorSlots=2), so the ring has four physical slots. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "components/profiles/idis_pack3/cosem/classes/nd_ic_profile_generic.h"
#include "components/profiles/idis_pack3/cosem/nd_profile_store.h"
#include "domains/common/store.h"

#define MEDIA_BYTES (4u * 32u)
#define SLOT_BYTES 32u
#define SECTOR_BYTES 64u

static uint8_t media[MEDIA_BYTES];
static nd_profile_store_storage_t storage;
static nd_profile_store_t *profile;
static nd_profile_get_cursor_t cursor;

static int media_read(void *ctx, uint32_t offset, uint8_t *buffer,
                      size_t length)
{
    (void)ctx;
    if (offset > MEDIA_BYTES || length > MEDIA_BYTES - offset) {
        return -1;
    }
    memcpy(buffer, media + offset, length);
    return 0;
}

static int media_write(void *ctx, uint32_t offset, const uint8_t *buffer,
                       size_t length)
{
    (void)ctx;
    if (offset > MEDIA_BYTES || length > MEDIA_BYTES - offset) {
        return -1;
    }
    memcpy(media + offset, buffer, length);
    return 0;
}

static int media_erase(void *ctx, uint32_t offset, size_t length)
{
    (void)ctx;
    if (offset > MEDIA_BYTES || length > MEDIA_BYTES - offset) {
        return -1;
    }
    memset(media + offset, 0xFF, length);
    return 0;
}

static const nd_store_t port = {
    .ctx = NULL,
    .read = media_read,
    .write = media_write,
    .erase = media_erase,
};

/* Matching = {1}: every record is one payload byte. */
static int match(void *ctx, uint8_t mode, uint16_t index,
                 const uint8_t *record, size_t length)
{
    (void)ctx;
    (void)mode;
    (void)index;
    if (record == NULL) {
        return ND_PG_SLOT_READ;
    }
    return length == 1 && record[0] == 1;
}

static int emit(void *ctx, const uint8_t *record, size_t length)
{
    (void)ctx;
    return length == 1 && record[0] == 1 ? 0 : -1;
}

static void observe(void)
{
    printf("MODE %u CURSOR %u COUNT %u EMITTED %u\n", (unsigned)cursor.mode,
           (unsigned)cursor.cursor, (unsigned)cursor.count,
           (unsigned)cursor.emitted);
    fflush(stdout);
}

int main(void)
{
    char command[16];
    unsigned value;
    uint8_t record;
    nd_datetime_t time = {.year = 2026, .month = 12, .day = 6};

    while (scanf("%15s", command) == 1) {
        if (strcmp(command, "INIT") == 0) {
            memset(media, 0xFF, sizeof(media));
            profile = nd_profile_store_of(&storage);
            if (nd_profile_store_init(&storage, (nd_store_t *)&port, 0u, 2u,
                                      SLOT_BYTES, SECTOR_BYTES, NULL) != 0) {
                fprintf(stderr, "profile store init failed\n");
                return 2;
            }
            memset(&cursor, 0, sizeof(cursor));
        } else if (strcmp(command, "APPEND") == 0) {
            if (scanf("%u", &value) != 1) {
                return 2;
            }
            record = (uint8_t)value;
            if (nd_profile_store_append(profile, &time, 0u, &record, 1u)
                != 0) {
                fprintf(stderr, "append failed\n");
                return 2;
            }
        } else if (strcmp(command, "START") == 0) {
            if (nd_profile_get_start(profile, &cursor) != 0) {
                return 2;
            }
        } else if (strcmp(command, "COUNT_STEP") == 0) {
            if (nd_profile_get_count_step(profile, &cursor, match, NULL)
                != 0) {
                return 2;
            }
        } else if (strcmp(command, "EMIT_START") == 0) {
            if (nd_profile_get_emit_start(&cursor) != 0) {
                return 2;
            }
        } else if (strcmp(command, "EMIT_STEP") == 0) {
            if (nd_profile_get_emit_step(profile, &cursor, match, NULL, emit,
                                         NULL) != 0) {
                return 2;
            }
        } else {
            fprintf(stderr, "unknown command %s\n", command);
            return 2;
        }
        observe();
    }
    return 0;
}
