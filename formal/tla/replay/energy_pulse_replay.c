/* Trace conformance adapter for formal/tla/replay/EnergyPulseTrace.tla.
 * The trace is at the public nd_pulse_store port boundary: attach, commit,
 * append, crash and re-attach. The printed values are the base blob and the
 * journal replay counts a consumer sees. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "components/storage/engine/pulse_store.h"

#define MEDIA_BYTES 640u
#define JOURNAL_BYTES 546u /* 544 metadata + two one-byte lanes */
#define BASE_BYTES 32u

static uint8_t media[MEDIA_BYTES];
static nd_pulse_store_storage_t storage;
static nd_pulse_store_t *port;
static int attached;
static int fail_next_program;

static int fake_read(void *ctx, uint32_t offset, uint8_t *buffer, size_t length)
{
    (void)ctx;
    if (offset > MEDIA_BYTES || length > MEDIA_BYTES - offset) {
        return -1;
    }
    memcpy(buffer, media + offset, length);
    return 0;
}

static int fake_program(void *ctx, uint32_t offset, const uint8_t *buffer,
                        size_t length)
{
    (void)ctx;
    if (fail_next_program) {
        fail_next_program = 0;
        return -1; /* the driver reports failure; the bit does not land */
    }
    if (offset > MEDIA_BYTES || length > MEDIA_BYTES - offset) {
        return -1;
    }
    for (size_t i = 0u; i < length; i++)
    {
        media[offset + i] &= buffer[i];
    }
    return 0;
}

static int fake_erase(void *ctx, uint32_t offset, uint32_t length)
{
    (void)ctx;
    if (offset > MEDIA_BYTES || length > MEDIA_BYTES - offset) {
        return -1;
    }
    memset(media + offset, 0xFF, length);
    return 0;
}

static const nd_block_ops_t ops = {
    .ctx = NULL,
    .read = fake_read,
    .program = fake_program,
    .erase = fake_erase,
    .size = MEDIA_BYTES,
    .erase_unit = 2u,
};

static void open_engine(void)
{
    nd_pulse_store_config_t config = {
        .block = &ops,
        .base_block = &ops,
        .journal_offset = 0u,
        .journal_bytes = JOURNAL_BYTES,
        .base_offset = {JOURNAL_BYTES, JOURNAL_BYTES + BASE_BYTES},
        .base_capacity = BASE_BYTES,
        .granularity = 2u,
    };
    if (nd_pulse_store_init(&storage, &config) != 0) {
        fprintf(stderr, "pulse store init failed\n");
        attached = 0;
        return;
    }
    port = nd_pulse_store_port(&storage);
    attached = 1;
}

static void count_sink(void *ctx, uint8_t lane, uint32_t count)
{
    uint32_t *counts = ctx;
    if ((lane % 2u) == 0u) {
        counts[0] += count;
    } else {
        counts[1] += count;
    }
}

static const char *status_name(nd_pulse_status_t status)
{
    switch (status) {
    case ND_PULSE_OK:
        return "OK";
    case ND_PULSE_EMPTY:
        return "EMPTY";
    case ND_PULSE_IO_ERROR:
        return "IOERROR";
    default:
        return "ERROR";
    }
}

static void observe(const char *append_status)
{
    uint8_t blob[8] = {0};
    size_t length = 0;
    uint32_t counts[2] = {0, 0};
    nd_pulse_status_t base_status;
    nd_pulse_status_t replay_status;
    const char *phase = "DETACHED";
    int generation = 0;
    int count0 = 0;
    int count1 = 0;

    if (!attached) {
        printf("PHASE %s GEN 0 C0 0 C1 0 R0 0 R1 0 APPEND %s\n", phase,
               append_status);
        fflush(stdout);
        return;
    }
    base_status = nd_pulse_store_base(port, blob, sizeof(blob), &length);
    if (base_status == ND_PULSE_OK) {
        phase = "ACTIVE";
        if (length >= 3u) {
            generation = blob[0];
            count0 = blob[1];
            count1 = blob[2];
        }
    } else if (base_status == ND_PULSE_EMPTY) {
        phase = "NO_BASE";
    } else {
        phase = "FAULT";
    }
    replay_status = nd_pulse_store_replay(port, count_sink, counts);
    printf("PHASE %s GEN %d C0 %d C1 %d R0 %u R1 %u APPEND %s\n", phase,
           generation, count0, count1, (unsigned)counts[0],
           (unsigned)counts[1],
           (replay_status == ND_PULSE_OK || replay_status == ND_PULSE_EMPTY)
               ? append_status : "REPLAY_ERROR");
    fflush(stdout);
}

int main(void)
{
    char command[32];
    unsigned generation, c0, c1, lane;
    while (scanf("%31s", command) == 1) {
        if (strcmp(command, "INIT") == 0) {
            memset(media, 0xFF, sizeof(media));
            attached = 0;
            observe("NONE");
        } else if (strcmp(command, "ATTACH") == 0) {
            open_engine();
            observe("NONE");
        } else if (strcmp(command, "COMMIT") == 0) {
            uint8_t blob[3];
            int status;
            if (scanf("%u %u %u", &generation, &c0, &c1) != 3) {
                return 2;
            }
            blob[0] = (uint8_t)generation;
            blob[1] = (uint8_t)c0;
            blob[2] = (uint8_t)c1;
            status = (int)nd_pulse_store_commit(port, blob, sizeof(blob));
            observe(status == 0 ? "OK" : "ERROR");
        } else if (strcmp(command, "APPEND") == 0) {
            int status;
            if (scanf("%u", &lane) != 1) {
                return 2;
            }
            status = (int)nd_pulse_store_append(port, (uint8_t)lane);
            observe(status == 0 ? "OK" : "ERROR");
        } else if (strcmp(command, "APPEND_FAIL") == 0) {
            int status;
            if (scanf("%u", &lane) != 1) {
                return 2;
            }
            fail_next_program = 1;
            status = (int)nd_pulse_store_append(port, (uint8_t)lane);
            observe(status == 0 ? "OK" : "ERROR");
        } else if (strcmp(command, "CRASH") == 0) {
            attached = 0;
            observe("NONE");
        } else {
            fprintf(stderr, "unknown command %s\n", command);
            return 2;
        }
    }
    return 0;
}
