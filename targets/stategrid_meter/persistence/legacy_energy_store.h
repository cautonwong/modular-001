#ifndef ND_TARGET_STATEGRID_LEGACY_ENERGY_STORE_H
#define ND_TARGET_STATEGRID_LEGACY_ENERGY_STORE_H

#include <stdint.h>

#include "domain/common/store.h"
#include "domain/metering/metering.h"
#include "domain/metering/pulse_store.h"

int legacy_energy_load(const nd_store_t *store, uint32_t block_offset,
                       metering_state_t *state);

int legacy_energy_save(const nd_store_t *store, uint32_t block_offset,
                       const metering_state_t *state);

/* Restore from the pulse store. EMPTY adopts the legacy 172-byte record once
 * and commits it as generation 1; a torn store returns -1 without importing
 * the legacy values. OK replays accepted pulses on top of the base. */
int legacy_energy_restore(nd_pulse_store_t *store, const nd_store_t *legacy,
                          uint32_t legacy_offset, metering_state_t *state);

/* Commit the current book as one whole 172-byte record. */
int legacy_energy_persist(nd_pulse_store_t *store,
                          const metering_state_t *state);

#endif
