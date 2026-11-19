#ifndef ND_PROFILE_STORE_H
#define ND_PROFILE_STORE_H

#include <stddef.h>
#include <stdint.h>

#include "domain/common/calendar.h"
#include "domain/common/store.h"

/* init returns this when the region holds a valid pre-v4 image. The caller
 * must reset the store explicitly or run the bench migration; appending would
 * silently drop the old records. */
#define ND_PROFILE_STORE_LEGACY_IMAGE (-2)

typedef struct {
    nd_store_t *store;
    uint32_t base_offset;   /* sector-aligned; slot 0 starts here */
    uint16_t capacity;      /* live records kept */
    uint16_t slot_size;     /* bytes per slot, at most 256 */
    uint16_t sector_slots;  /* slots per erase sector; 0 = no sector erase */
    uint16_t head;          /* next write slot, 0 .. phys_slots-1 */
    uint16_t entries;       /* live records, 0 .. capacity */
    uint16_t next_sequence; /* sequence of the next record */
} nd_profile_store_t;

int nd_profile_store_init(nd_profile_store_t *profile, nd_store_t *store,
                          uint32_t base_offset, uint16_t capacity,
                          uint16_t slot_size, uint32_t sector_size);
int nd_profile_store_append(nd_profile_store_t *profile,
                            const nd_datetime_t *time, uint8_t status,
                            const uint8_t *record, size_t length);
int nd_profile_store_read(const nd_profile_store_t *profile, uint32_t index,
                          uint8_t *record, size_t capacity, size_t *length);
int nd_profile_store_reset(nd_profile_store_t *profile);
uint16_t nd_profile_store_entries(const nd_profile_store_t *profile);
uint16_t nd_profile_store_capacity(const nd_profile_store_t *profile);

#endif
