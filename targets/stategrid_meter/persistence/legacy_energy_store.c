#include "targets/stategrid_meter/persistence/legacy_energy_store.h"

#include <string.h>

#include "domain/metering/pulse_lane.h"
#include "targets/stategrid_meter/persistence/legacy_energy_codec.h"
#include "targets/stategrid_meter/persistence/legacy_energy_record.h"

static uint32_t energy_offset(uint32_t block_offset)
{
    return block_offset + ND_LEGACY_ENERGY_OFFSET_IN_BLOCK;
}

int legacy_energy_load(const nd_store_t *store, uint32_t block_offset,
                       metering_state_t *state)
{
    legacy_energy_record_t record;
    int result = nd_store_read(store, energy_offset(block_offset),
                               (uint8_t *)&record, sizeof(record));
    if (result != 0) {
        return result;
    }

    nd_metering_snapshot_t snapshot;
    legacy_energy_decode(&record, &snapshot);
    metering_import(state, &snapshot);
    return 0;
}

int legacy_energy_save(const nd_store_t *store, uint32_t block_offset,
                       const metering_state_t *state)
{
    legacy_energy_record_t record;
    int result = nd_store_read(store, energy_offset(block_offset),
                               (uint8_t *)&record, sizeof(record));
    if (result != 0) {
        return result;
    }

    nd_metering_snapshot_t snapshot;
    metering_export(state, &snapshot);
    legacy_energy_encode(&snapshot, &record);
    return nd_store_write(store, energy_offset(block_offset),
                          (const uint8_t *)&record, sizeof(record));
}

static void legacy_energy_replay(void *ctx, uint8_t lane, uint32_t count)
{
    metering_state_t *state = ctx;

    metering_add_pulses(state, nd_energy_pulse_lane_direction(lane),
                        nd_energy_pulse_lane_tariff(lane), count);
}

int legacy_energy_restore(nd_pulse_store_t *store, const nd_store_t *legacy,
                          uint32_t legacy_offset, metering_state_t *state)
{
    legacy_energy_record_t record;
    nd_metering_snapshot_t snapshot;
    nd_pulse_status_t status;
    size_t length = 0;

    if (store == NULL || legacy == NULL || state == NULL) {
        return -1;
    }
    status = nd_pulse_store_base(store, (uint8_t *)&record, sizeof(record),
                                 &length);
    if (status == ND_PULSE_OK) {
        if (length != sizeof(record) || !legacy_energy_valid(&record)) {
            return -1;
        }
        legacy_energy_decode(&record, &snapshot);
        metering_import(state, &snapshot);
    } else if (status == ND_PULSE_EMPTY) {
        /* First boot after the upgrade: adopt the legacy record once. A
         * blank or corrupt legacy record carries no trusted energy, so the
         * book starts at zero instead of importing 0xFF words. */
        if (nd_store_read(legacy, legacy_offset, (uint8_t *)&record,
                          sizeof(record)) != 0) {
            return -1;
        }
        if (legacy_energy_valid(&record)) {
            legacy_energy_decode(&record, &snapshot);
        } else {
            memset(&snapshot, 0, sizeof(snapshot));
        }
        metering_import(state, &snapshot);
        if (legacy_energy_persist(store, state) != 0) {
            return -1;
        }
    } else {
        /* FULL or ERROR: a torn store must surface as a storage fault, never
         * fall back to the stale legacy record. */
        return -1;
    }
    status = nd_pulse_store_replay(store, legacy_energy_replay, state);
    return status == ND_PULSE_OK || status == ND_PULSE_EMPTY ? 0 : -1;
}

int legacy_energy_persist(nd_pulse_store_t *store, const metering_state_t *state)
{
    legacy_energy_record_t record;
    nd_metering_snapshot_t snapshot;

    if (store == NULL || state == NULL) {
        return -1;
    }
    memset(&record, 0, sizeof(record));
    metering_export(state, &snapshot);
    legacy_energy_encode(&snapshot, &record);
    legacy_energy_seal(&record);
    return nd_pulse_store_commit(store, (const uint8_t *)&record,
                                 sizeof(record))
                   == ND_PULSE_OK
               ? 0
               : -1;
}
