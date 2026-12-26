#include "components/profiles/idis_pack3/cosem/nd_idis_calibration.h"

#include <stddef.h>
#include <string.h>

#include "components/storage/memory/blobstore.h"

static int record_valid(const nd_idis_calibration_record_t *record)
{
    return record->magic == ND_IDIS_CALIBRATION_MAGIC && record->voltage > 0
           && record->current > 0 && record->power > 0;
}

static int read_record(const nd_store_t *store, uint32_t offset,
                       nd_idis_calibration_record_t *record)
{
    uint8_t tail[ND_BLOBSTORE_CRC_BYTES];

    if (nd_store_read(store, offset, (uint8_t *)record,
                      sizeof(*record)) != 0
        || nd_store_read(store, offset + (uint32_t)sizeof(*record), tail,
                         sizeof(tail)) != 0) {
        return 0;
    }
    if (tail[0] == 0xFFu && tail[1] == 0xFFu) {
        /* Production-tool records are 16 B with no checksum tail. */
        return 1;
    }
    uint16_t stored = (uint16_t)(((uint16_t)tail[0] << 8) | tail[1]);
    uint16_t crc = nd_blobstore_crc16(ND_BLOBSTORE_CRC16_INIT,
                                      (const uint8_t *)record,
                                      sizeof(*record));
    return stored == crc;
}

nd_idis_calibration_status_t nd_idis_calibration_load(
    nd_idis_calibration_record_t *record, const nd_store_t *store)
{
    if (record == NULL || store == NULL) {
        return ND_IDIS_CALIBRATION_FAULT;
    }

    nd_idis_calibration_record_t current = {0};
    int current_read =
        read_record(store, ND_IDIS_CALIBRATION_OFFSET, &current);
    if (current_read && record_valid(&current)) {
        *record = current;
        return ND_IDIS_CALIBRATION_LOADED;
    }

    nd_idis_calibration_record_t legacy = {0};
    int legacy_read =
        read_record(store, ND_IDIS_CALIBRATION_LEGACY_OFFSET, &legacy);
    if (legacy_read && record_valid(&legacy)) {
        *record = legacy;
        /* A failed rewrite is retried on the next boot; the record is still
         * usable from the legacy slot. */
        uint8_t blob[ND_IDIS_CALIBRATION_RECORD_SIZE
                      + ND_BLOBSTORE_CRC_BYTES];
        memcpy(blob, &legacy, sizeof(legacy));
        uint16_t crc = nd_blobstore_crc16(ND_BLOBSTORE_CRC16_INIT, blob,
                                          sizeof(legacy));
        blob[ND_IDIS_CALIBRATION_RECORD_SIZE] = (uint8_t)(crc >> 8);
        blob[ND_IDIS_CALIBRATION_RECORD_SIZE + 1u] = (uint8_t)crc;
        (void)nd_store_write(store, ND_IDIS_CALIBRATION_OFFSET, blob,
                             sizeof(blob));
        return ND_IDIS_CALIBRATION_ADOPTED;
    }

    if ((current_read && current.magic == ND_IDIS_CALIBRATION_MAGIC)
        || (legacy_read && legacy.magic == ND_IDIS_CALIBRATION_MAGIC)) {
        return ND_IDIS_CALIBRATION_FAULT;
    }
    if (nd_idis_registry_covers(store, ND_IDIS_REGISTRY_EEPROM_OFFSET,
                                ND_IDIS_CALIBRATION_LEGACY_OFFSET)) {
        return ND_IDIS_CALIBRATION_LOST;
    }
    return ND_IDIS_CALIBRATION_NONE;
}

uint16_t nd_idis_calibration_fault_event(nd_idis_calibration_status_t status)
{
    switch (status) {
    case ND_IDIS_CALIBRATION_FAULT:
    case ND_IDIS_CALIBRATION_LOST:
        return ND_IDIS_CALIBRATION_FAULT_EVENT;
    case ND_IDIS_CALIBRATION_NONE:
    case ND_IDIS_CALIBRATION_LOADED:
    case ND_IDIS_CALIBRATION_ADOPTED:
        break;
    }
    return 0;
}
