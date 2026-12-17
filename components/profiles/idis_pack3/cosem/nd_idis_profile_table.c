#include "components/profiles/idis_pack3/cosem/nd_idis_profile_table.h"

#include <string.h>

_Static_assert(PROFILE_SLOT_BYTES == 128u,
               "the region macro counts 128-byte slots");

typedef struct {
    nd_obis_t ln;
    uint32_t base_offset;
    uint32_t capture_period;
    uint16_t capacity;
    uint16_t slot_size;
    uint8_t compressed;
    uint8_t delta;
    uint8_t capture_count;
    uint8_t capture_first;
} nd_idis_profile_desc_t;

_Static_assert(sizeof(nd_idis_profile_desc_t) == 24u,
               "profile descriptor table must stay compact");

#include "nd_idis_profile_table.inc"

_Static_assert(ND_IDIS_PROFILE_TABLE_COUNT == ND_IDIS_PROFILE_GEN_COUNT,
               "generated profile count must match the table header");
_Static_assert(ND_IDIS_PROFILE_GEN_LAYOUT_VERSION == 4u,
               "profile table expects layout version 4");
_Static_assert(sizeof(capture_pool) / sizeof(capture_pool[0])
                   == ND_IDIS_PROFILE_GEN_CAPTURE_COUNT,
               "generated capture count mismatch");
_Static_assert(ND_IDIS_PROFILE_GEN_CAPTURE_COUNT <= 255u,
               "profile capture_first index must fit uint8_t");
_Static_assert(ND_IDIS_PROFILE_GEN_END_OFFSET <= ND_IDIS_RELEASE_MARKER_OFFSET,
               "the release marker sector must follow the last region");
_Static_assert(ND_IDIS_RELEASE_MARKER_OFFSET
                       + ND_IDIS_RELEASE_MARKER_BYTES
                   <= ND_IDIS_PROFILE_FLASH_BYTES,
               "profile regions and marker must fit the 640 KiB budget");

static int desc_is_valid(const nd_idis_profile_desc_t *desc)
{
    size_t pool_size = sizeof(capture_pool) / sizeof(capture_pool[0]);

    return desc->capture_count <= ND_IDIS_PROFILE_MAX_CAPTURES
           && (size_t)desc->capture_first + desc->capture_count <= pool_size
           && desc->slot_size == PROFILE_SLOT_BYTES
           && (uint64_t)desc->base_offset
                      + PROFILE_REGION_BYTES(desc->capacity)
                  <= ND_IDIS_RELEASE_MARKER_OFFSET;
}

int nd_idis_profile_table_build(nd_idis_profile_config_t *configs, uint8_t max,
                                nd_store_t *flash,
                                const nd_clock_port_t *clock,
                                const nd_profile_watchdog_t *watchdog)
{
    if (configs == NULL || flash == NULL || clock == NULL
        || max < ND_IDIS_PROFILE_TABLE_COUNT) {
        return -1;
    }
    for (uint8_t index = 0; index < ND_IDIS_PROFILE_TABLE_COUNT; index++) {
        const nd_idis_profile_desc_t *desc = &table[index];
        if (!desc_is_valid(desc)) {
            return -1;
        }
        configs[index] = (nd_idis_profile_config_t){
            .ln = desc->ln,
            .store = flash,
            .base_offset = desc->base_offset,
            .capacity = desc->capacity,
            .slot_size = desc->slot_size,
            .sector_size = PROFILE_SECTOR_BYTES,
            .store_opts = {
                .legacy_base_offset = legacy_base_offsets[index],
                .watchdog = watchdog,
            },
            .clock = clock,
            .capture_count = desc->capture_count,
            .capture_period = desc->capture_period,
            .compressed = desc->compressed,
            .delta = desc->delta,
        };
        memcpy(configs[index].captures,
               &capture_pool[desc->capture_first],
               (size_t)desc->capture_count * sizeof(nd_capture_object_t));
    }
    return ND_IDIS_PROFILE_TABLE_COUNT;
}

int nd_idis_profile_table_init(nd_idis_profiles_t *profiles, nd_store_t *flash,
                               const nd_clock_port_t *clock,
                               const nd_profile_watchdog_t *watchdog,
                               uint8_t reset_legacy)
{
    if (profiles == NULL || flash == NULL || clock == NULL) {
        return -1;
    }
    memset(profiles, 0, sizeof(*profiles));
    nd_idis_release_marker_t marker = {
        .store = flash,
        .offset = ND_IDIS_RELEASE_MARKER_OFFSET,
    };
    int release_pending = nd_idis_profiles_marker_begin(profiles, &marker,
                                                         watchdog);
    if (release_pending < 0) {
        return -1;
    }
    uint8_t legacy = 0;
    for (uint8_t index = 0; index < ND_IDIS_PROFILE_TABLE_COUNT; index++) {
        const nd_idis_profile_desc_t *desc = &table[index];
        if (!desc_is_valid(desc)) {
            return -1;
        }
        nd_profile_store_opts_t opts = {
            .legacy_base_offset = legacy_base_offsets[index],
            .watchdog = watchdog,
        };
        int status = nd_idis_profile_init(
            &profiles->items[index], flash, desc->base_offset, desc->capacity,
            desc->slot_size, PROFILE_SECTOR_BYTES, &opts, &desc->ln, clock,
            &capture_pool[desc->capture_first], desc->capture_count,
            desc->capture_period, desc->compressed, desc->delta);
        if (status == ND_PROFILE_STORE_LEGACY_IMAGE) {
            if (reset_legacy == 0 || release_pending) {
                legacy = 1;
            } else if (nd_profile_store_reset(
                           profiles->items[index].store) != 0) {
                return -1;
            }
            continue;
        }
        if (status != 0) {
            return -1;
        }
    }
    profiles->count = ND_IDIS_PROFILE_TABLE_COUNT;
    if (legacy != 0 || release_pending) {
        for (uint8_t index = 0; index < ND_IDIS_PROFILE_TABLE_COUNT; index++) {
            nd_profile_store_hold(profiles->items[index].store);
        }
    }
    return ND_IDIS_PROFILE_TABLE_COUNT;
}

int nd_idis_profile_table_boot(nd_idis_profiles_t *profiles, nd_store_t *flash,
                               const nd_clock_port_t *clock,
                               const nd_profile_watchdog_t *watchdog)
{
    return nd_idis_profile_table_init(profiles, flash, clock, watchdog, 0) > 0
               ? 0
               : -1;
}
