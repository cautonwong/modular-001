#ifndef ND_PROFILE_STORE_H
#define ND_PROFILE_STORE_H

#include <stddef.h>
#include <stdint.h>

#include "domains/common/calendar.h"
#include "domains/common/store.h"

/* init returns this when the region holds a valid pre-v4 image. The store is
 * then held: appends are refused so the old image is never overwritten. The
 * caller runs nd_idis_profiles_release_legacy or nd_profile_store_reset. */
#define ND_PROFILE_STORE_LEGACY_IMAGE (-2)
#define ND_PROFILE_STORE_LEGACY_NONE 0xFFFFFFFFu

/* Called after every store read during init. The boot scan reads hundreds of
 * KiB over bit-bang SPI, so the target feeds its watchdog here. */
typedef struct {
    void *ctx;
    void (*feed)(void *ctx);
} nd_profile_watchdog_t;

/* Feed the watchdog through one out-of-line callback site shared by every
 * profile and release-marker scan. */
void nd_profile_watchdog_feed(const nd_profile_watchdog_t *watchdog);

/* Init policy that is not part of the persisted layout. */
typedef struct {
    /* Pre-v4 base, probed only while the v4 ring is empty. */
    uint32_t legacy_base_offset; /* ND_PROFILE_STORE_LEGACY_NONE = no probe */
    const nd_profile_watchdog_t *watchdog; /* NULL = no feed */
} nd_profile_store_opts_t;

typedef struct nd_profile_store nd_profile_store_t;

#if UINTPTR_MAX > 0xFFFFFFFFu
#define ND_PROFILE_STORE_STORAGE_BYTES 48u
#else
#define ND_PROFILE_STORE_STORAGE_BYTES 32u
#endif
typedef union {
    uint8_t bytes[ND_PROFILE_STORE_STORAGE_BYTES];
    uintptr_t align;
} nd_profile_store_storage_t;

static inline nd_profile_store_t *
nd_profile_store_of(nd_profile_store_storage_t *storage)
{
    return (nd_profile_store_t *)(void *)storage;
}

static inline const nd_profile_store_t *
nd_profile_store_of_const(const nd_profile_store_storage_t *storage)
{
    return (const nd_profile_store_t *)(const void *)storage;
}

static inline nd_profile_store_storage_t *
nd_profile_store_storage_of(nd_profile_store_t *profile)
{
    return (nd_profile_store_storage_t *)(void *)profile;
}

/* Ring position frozen for one response. read_at derives the slot from these
 * and rejects a record whose stored sequence moved after the snapshot. A GET
 * takes one for its count and write passes; class-7 methods 3 and 4 take one
 * for their row reads. */
typedef struct {
    uint16_t head;
    uint16_t entries;
    uint16_t next_sequence;
} nd_profile_store_snapshot_t;

int nd_profile_store_init(nd_profile_store_storage_t *storage,
                          nd_store_t *store, uint32_t base_offset,
                          uint16_t capacity, uint16_t slot_size,
                          uint32_t sector_size,
                          const nd_profile_store_opts_t *opts);
int nd_profile_store_append(nd_profile_store_t *profile,
                            const nd_datetime_t *time, uint8_t status,
                            const uint8_t *record, size_t length);
void nd_profile_store_snapshot(const nd_profile_store_t *profile,
                               nd_profile_store_snapshot_t *snapshot);
int nd_profile_store_read_at(const nd_profile_store_t *profile,
                             const nd_profile_store_snapshot_t *snapshot,
                             uint32_t index, uint8_t *record, size_t capacity,
                             size_t *length);
int nd_profile_store_read(const nd_profile_store_t *profile, uint32_t index,
                          uint8_t *record, size_t capacity, size_t *length);
/* Resets this ring and clears this store's hold. Releasing one store while
 * another still holds lets this ring's next sector erase destroy an
 * overlapping pre-v4 image; object-model callers use nd_idis_profiles_reset,
 * and only nd_idis_profiles_release_legacy discards all holds. */
int nd_profile_store_reset(nd_profile_store_t *profile);
/* Fail closed: refuse appends so a retained pre-v4 image cannot be
 * overwritten. Cleared only by a successful reset. */
void nd_profile_store_hold(nd_profile_store_t *profile);
uint16_t nd_profile_store_entries(const nd_profile_store_t *profile);
uint16_t nd_profile_store_head(const nd_profile_store_t *profile);
uint16_t nd_profile_store_capacity(const nd_profile_store_t *profile);
uint8_t nd_profile_store_legacy(const nd_profile_store_t *profile);
/* Test seam: replaces the backing store after init, for fault injection. */
void nd_profile_store_bind_store(nd_profile_store_t *profile, nd_store_t *store);

#endif
