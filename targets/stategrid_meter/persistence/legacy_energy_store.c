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

/* The old firmware set this word before writing the power-off record and
 * cleared it after the next boot consumed it. */
#define LEGACY_POWEROFF_FLAG 0x5AA5u

static int read_poweroff_record(const legacy_energy_sources_t *sources,
                                legacy_energy_record_t *record)
{
    return nd_store_read(sources->eeprom, sources->poweroff_offset,
                         (uint8_t *)record, sizeof(*record));
}

/* EC2 stores the energy item through Energy_chksum and the month item from
 * MonthEnegery_dec; together they cover the same 172 bytes as EC1. */
static int read_backup_record(const legacy_energy_sources_t *sources,
                              legacy_energy_record_t *record)
{
    size_t energy_bytes =
        offsetof(legacy_energy_record_t, month_energy_dec);

    if (nd_store_read(sources->backup, sources->backup_energy,
                      (uint8_t *)record, energy_bytes) != 0) {
        return -1;
    }
    return nd_store_read(sources->backup, sources->backup_month,
                         (uint8_t *)record + energy_bytes,
                         sizeof(*record) - energy_bytes);
}

/* Import a sealed record; 0 means it was blank or corrupt and nothing changed. */
static int use_legacy_record(const legacy_energy_record_t *record,
                             metering_state_t *state)
{
    nd_metering_snapshot_t snapshot;

    if (!legacy_energy_valid(record)) {
        return 0;
    }
    legacy_energy_decode(record, &snapshot);
    metering_import(state, &snapshot);
    return 1;
}

/* Mirror Check_EC_recover: the power-off record is authoritative only while
 * the flag is set; once a boot consumed it, EC2 is the newer backup. */
static int adopt_legacy_energy(const legacy_energy_sources_t *sources,
                               metering_state_t *state)
{
    legacy_energy_record_t poweroff;
    legacy_energy_record_t backup;
    nd_metering_snapshot_t snapshot;
    uint16_t flag = 0;
    int poweroff_read;
    int backup_read = -1;

    if (nd_store_read(sources->eeprom, sources->flag_offset,
                      (uint8_t *)&flag, sizeof(flag)) != 0) {
        /* Without the flag the source order is unknown; adopting zero could
         * regress the total, so surface the fault and retry later. */
        return -1;
    }
    poweroff_read = read_poweroff_record(sources, &poweroff);
    if (sources->backup != NULL) {
        /* The parameter manager reports a bad item checksum the same way as a
         * bus error, so an unreadable EC2 means "no valid backup". */
        backup_read = read_backup_record(sources, &backup);
    }

    if (flag == LEGACY_POWEROFF_FLAG) {
        if (poweroff_read == 0 && use_legacy_record(&poweroff, state)) {
            return 0;
        }
        if (backup_read == 0 && use_legacy_record(&backup, state)) {
            return 0;
        }
    } else {
        if (backup_read == 0 && use_legacy_record(&backup, state)) {
            return 0;
        }
        if (poweroff_read == 0 && use_legacy_record(&poweroff, state)) {
            return 0;
        }
    }

    /* Blank or corrupt sources carry no trusted energy; start at zero like
     * the old boot path. An unreadable power-off record with no valid source
     * at all is a bus fault, not a zero meter. */
    if (poweroff_read != 0) {
        return -1;
    }
    memset(&snapshot, 0, sizeof(snapshot));
    metering_import(state, &snapshot);
    return 0;
}

int legacy_energy_restore(nd_pulse_store_t *store,
                          const legacy_energy_sources_t *sources,
                          metering_state_t *state)
{
    legacy_energy_record_t record;
    nd_metering_snapshot_t snapshot;
    nd_pulse_status_t status;
    size_t length = 0;

    if (store == NULL || sources == NULL || state == NULL) {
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
        /* First boot after the upgrade: adopt the legacy sources once. */
        if (adopt_legacy_energy(sources, state) != 0) {
            return -1;
        }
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
