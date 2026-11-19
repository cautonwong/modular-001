#ifndef ND_IDIS_PROFILE_TABLE_H
#define ND_IDIS_PROFILE_TABLE_H

#include <stdint.h>

#include "domain/common/store.h"
#include "targets/idis_ip_meter_freertos/cosem/nd_clock_port.h"
#include "targets/idis_ip_meter_freertos/cosem/nd_idis_profiles.h"

#define ND_IDIS_PROFILE_TABLE_COUNT 22

_Static_assert(ND_IDIS_PROFILE_TABLE_COUNT <= ND_IDIS_PROFILE_MAX,
               "profile table must fit the profiles aggregate");

/* Each profile owns whole sectors: capacity slots plus one spare sector the
 * ring erases before it reuses the sector. */
#define PROFILE_SECTOR_BYTES 4096u
#define PROFILE_SLOT_BYTES 128u
#define PROFILE_SECTOR_SLOTS (PROFILE_SECTOR_BYTES / PROFILE_SLOT_BYTES)
#define PROFILE_REGION_BYTES(cap_slots)                                      \
    ((((cap_slots) + PROFILE_SECTOR_SLOTS - 1u) / PROFILE_SECTOR_SLOTS + 1u) \
     * PROFILE_SECTOR_BYTES)

/* The largest region ends below 640 KiB. */
#define ND_IDIS_PROFILE_FLASH_BYTES (640u * 1024u)

/*
 * Fills one config per Pack3 profile in IDIS object order. Every profile uses
 * the same flash store and clock; the caller passes both once.
 * Returns the number of configs written, or -1 when max is too small.
 */
int nd_idis_profile_table_build(nd_idis_profile_config_t *configs, uint8_t max,
                                nd_store_t *flash,
                                const nd_clock_port_t *clock);

/* Initializes all 22 profile states without a temporary config array. */
int nd_idis_profile_table_init(nd_idis_profiles_t *profiles, nd_store_t *flash,
                               const nd_clock_port_t *clock);

#endif
