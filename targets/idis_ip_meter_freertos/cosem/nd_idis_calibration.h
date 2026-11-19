#ifndef ND_IDIS_CALIBRATION_H
#define ND_IDIS_CALIBRATION_H

#include <stdint.h>

#include "domain/common/store.h"
#include "targets/idis_ip_meter_freertos/cosem/nd_idis_energy_store.h"
#include "targets/idis_ip_meter_freertos/cosem/nd_idis_registry.h"

/*
 * Factory scale calibration written by the production tool.
 *
 * The record format is fixed: magic plus three positive int32 factors, 16
 * bytes. It used to live at 0xE000, which is registry entry 255 of the
 * registry's 360-entry maximum blob, so saving a registry of 255+ entries
 * overwrote the calibration. The slot now sits in the measured-free gap
 * between the registry tail and the energy snapshots.
 */
#define ND_IDIS_CALIBRATION_MAGIC 0x43414C31u
#define ND_IDIS_CALIBRATION_LEGACY_OFFSET 0xE000u
#define ND_IDIS_CALIBRATION_OFFSET 0xE400u

typedef struct {
    uint32_t magic;
    int32_t voltage;
    int32_t current;
    int32_t power;
} nd_idis_calibration_record_t;

#define ND_IDIS_CALIBRATION_RECORD_SIZE 16u
_Static_assert(sizeof(nd_idis_calibration_record_t)
                   == ND_IDIS_CALIBRATION_RECORD_SIZE,
               "calibration record format is fixed by the production tool");

/* The EEPROM map is a product contract, so every constant is pinned to its
 * measured value. A one-sided edit of any boundary fails the build instead of
 * silently overlapping the next region. */
_Static_assert(ND_IDIS_REGISTRY_EEPROM_OFFSET == 0xD800u,
               "registry slot moved");
_Static_assert(ND_IDIS_CALIBRATION_OFFSET == 0xE400u,
               "calibration slot moved");
_Static_assert(ND_IDIS_ENERGY_BASE_OFFSET == 0xE800u,
               "energy base slot moved");
_Static_assert(ND_IDIS_ENERGY_BASE_ALT_OFFSET == 0xEC00u,
               "energy alternate slot moved");
_Static_assert(ND_IDIS_REGISTRY_EEPROM_OFFSET + ND_IDIS_REGISTRY_HEADER_SIZE
                       + ND_IDIS_REGISTRY_MAX * ND_IDIS_REGISTRY_ENTRY_SIZE
                       + ND_IDIS_REGISTRY_TRAILER_SIZE
                   <= ND_IDIS_CALIBRATION_OFFSET,
               "calibration must start after the registry maximum blob");
_Static_assert(ND_IDIS_CALIBRATION_OFFSET + ND_IDIS_CALIBRATION_RECORD_SIZE
                   <= ND_IDIS_ENERGY_BASE_OFFSET,
               "calibration must end before the energy base");
_Static_assert(ND_IDIS_ENERGY_BASE_OFFSET + ND_IDIS_ENERGY_BASE_BYTES
                   == ND_IDIS_ENERGY_BASE_ALT_OFFSET,
               "energy snapshot slots must be adjacent");
_Static_assert(ND_IDIS_ENERGY_BASE_ALT_OFFSET + ND_IDIS_ENERGY_BASE_BYTES
                   <= 0x10000u,
               "energy snapshots must fit the 16-bit EEPROM address space");

typedef enum {
    /* No record in either slot: the caller keeps the compiled defaults. */
    ND_IDIS_CALIBRATION_NONE = 0,
    /* The record was read from the current slot. */
    ND_IDIS_CALIBRATION_LOADED,
    /* The record was adopted from the legacy slot and rewritten once. */
    ND_IDIS_CALIBRATION_ADOPTED,
    /* A slot carries the magic but not a usable record. The caller must
     * report the fault and keep the compiled defaults. */
    ND_IDIS_CALIBRATION_FAULT,
} nd_idis_calibration_status_t;

/*
 * Loads the calibration and performs the one-time move out of the registry
 * range. Adoption is idempotent: once the current slot validates, the legacy
 * slot is never read or written again.
 *
 * The 16-byte record has no checksum field. Its integrity contract is the
 * magic plus three positive factors, the predicate the pre-move loader used;
 * a CRC field would change the format the production tool writes. A slot
 * that carries the magic but fails the factors is a fault. A slot without
 * the magic is indistinguishable from an unwritten one.
 */
nd_idis_calibration_status_t nd_idis_calibration_load(
    nd_idis_calibration_record_t *record, const nd_store_t *store);

#endif
