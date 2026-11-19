#ifndef ND_INFRA_STORAGE_PULSE_SNAPSHOT_H
#define ND_INFRA_STORAGE_PULSE_SNAPSHOT_H

#include <stdint.h>

#include "domain/metering/pulse_store.h"
#include "infra/storage/block.h"

#define ND_PULSE_SNAPSHOT_STORAGE_SIZE 32u

typedef union {
    uint64_t align;
    uint8_t bytes[ND_PULSE_SNAPSHOT_STORAGE_SIZE];
} nd_pulse_snapshot_storage_t;

/* The fallback for products without the ROM for the journal. append advances
 * nothing; commit rewrites the whole record. The loss window is every pulse
 * since the previous commit. */
typedef struct {
    const nd_block_ops_t *block;
    uint32_t offset;
    uint32_t blob_bytes;
} nd_pulse_snapshot_config_t;

int nd_pulse_snapshot_init(nd_pulse_snapshot_storage_t *storage,
                           const nd_pulse_snapshot_config_t *config);
nd_pulse_store_t *nd_pulse_snapshot_port(nd_pulse_snapshot_storage_t *storage);

#endif
