/* Trace conformance adapter for formal/tla/replay/SnapshotTrace.tla.
 * Every TLA write stage maps to a program-limited nd_pulse_snapshot commit;
 * the printed scan is what a consumer sees after a reboot. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "components/storage/engine/pulse_snapshot.h"

#define MEDIA_BYTES 128u

static uint8_t media[MEDIA_BYTES];
static int programs_left = -1; /* -1 unlimited; otherwise programs allowed */
static nd_pulse_snapshot_storage_t storage;
static nd_pulse_store_t *port;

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
    if (programs_left == 0) {
        return -1;
    }
    if (programs_left > 0) {
        programs_left--;
    }
    if (offset > MEDIA_BYTES || length > MEDIA_BYTES - offset) {
        return -1;
    }
    memcpy(media + offset, buffer, length);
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
    .erase_unit = 1u,
};

static void open_engine(void)
{
    nd_pulse_snapshot_config_t config = {
        .block = &ops,
        .offset = 0u,
        .blob_bytes = 1u,
    };
    if (nd_pulse_snapshot_init(&storage, &config) != 0) {
        fprintf(stderr, "snapshot init failed\n");
    }
    port = nd_pulse_snapshot_port(&storage);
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

static void observe(const char *commit)
{
    uint8_t blob[8];
    size_t length = 0;
    int generation = 0;
    int value = 0;
    nd_pulse_status_t status = nd_pulse_store_base(port, blob, sizeof(blob),
                                                   &length);
    if (status == ND_PULSE_OK && length >= 1u) {
        generation = blob[0];
        value = blob[0];
    }
    printf("SCAN %s GEN %d VALUE %d COMMIT %s\n", status_name(status),
           generation, value, commit);
    fflush(stdout);
}

int main(void)
{
    char command[32];
    unsigned generation, writes;
    while (scanf("%31s", command) == 1) {
        if (strcmp(command, "INIT") == 0) {
            memset(media, 0xFF, sizeof(media));
            open_engine();
            observe("NONE");
        } else if (strcmp(command, "ATTEMPT") == 0) {
            uint8_t blob;
            int status;
            if (scanf("%u %u", &generation, &writes) != 2) {
                return 2;
            }
            blob = (uint8_t)generation;
            /* A fresh engine per step: the observation is the media state a
             * consumer sees after a reboot, not the previous attempt's RAM. */
            open_engine();
            programs_left = (int)writes;
            status = (int)nd_pulse_store_commit(port, &blob, 1u);
            programs_left = -1;
            open_engine();
            observe(status == 0 ? "OK" : "ERROR");
        } else if (strcmp(command, "CRASH") == 0) {
            open_engine();
            observe("NONE");
        } else if (strcmp(command, "START") == 0
                   || strcmp(command, "FINISH") == 0
                   || strcmp(command, "RESUME") == 0) {
            open_engine();
            observe("NONE");
        } else {
            fprintf(stderr, "unknown command %s\n", command);
            return 2;
        }
    }
    return 0;
}
