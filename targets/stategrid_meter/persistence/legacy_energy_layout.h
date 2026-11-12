#ifndef ND_TARGET_STATEGRID_LEGACY_ENERGY_LAYOUT_H
#define ND_TARGET_STATEGRID_LEGACY_ENERGY_LAYOUT_H

#include <stddef.h>
#include <stdint.h>

#include "kernel/legacy_control_block.h"
#include "targets/stategrid_meter/persistence/legacy_energy_record.h"

/*
 * Byte spans used by the legacy energy backup and restore code. The legacy
 * struct stays the source of truth; this header is the only place outside the
 * struct definition that turns its fields into offsets and sizes.
 */

/* active_p from the start of the persistent section. */
static inline uint32_t legacy_energy_persistent_offset(void)
{
    return (uint32_t)(offsetof(struct mbase_control_block_t, active_p) -
                      offsetof(struct mbase_control_block_t, persistent_section_start));
}

/* ec_save_success from the start of the persistent section. */
static inline uint32_t legacy_energy_ec_offset(void)
{
    return (uint32_t)(offsetof(struct mbase_control_block_t, ec_save_success) -
                      offsetof(struct mbase_control_block_t, persistent_section_start));
}

/* active_p through the energy EC label. */
static inline uint16_t legacy_energy_block_span(void)
{
    return (uint16_t)(offsetof(struct mbase_control_block_t, persistent_energy_EC_label) -
                      offsetof(struct mbase_control_block_t, active_p));
}

/* active_p through the energy checksum. */
static inline uint16_t legacy_energy_checksum_span(void)
{
    return (uint16_t)(offsetof(struct mbase_control_block_t, Energy_chksum) -
                      offsetof(struct mbase_control_block_t, active_p));
}

/* MonthEnegery_dec through the use-energy checksum. */
static inline uint16_t legacy_energy_use_checksum_span(void)
{
    return (uint16_t)(offsetof(struct mbase_control_block_t, UseEnergy_chksum) -
                      offsetof(struct mbase_control_block_t, MonthEnegery_dec));
}

static inline uint16_t legacy_energy_checksum_size(void)
{
    return (uint16_t)sizeof(((struct mbase_control_block_t *)0)->Energy_chksum);
}

static inline uint16_t legacy_energy_use_checksum_size(void)
{
    return (uint16_t)sizeof(((struct mbase_control_block_t *)0)->UseEnergy_chksum);
}

static inline uint16_t legacy_energy_ec_size(void)
{
    return (uint16_t)sizeof(((struct mbase_control_block_t *)0)->ec_save_success);
}

_Static_assert(offsetof(struct mbase_control_block_t, active_p) -
                       offsetof(struct mbase_control_block_t, persistent_section_start) ==
                   ND_LEGACY_ENERGY_OFFSET_IN_BLOCK,
               "energy record offset changed");

#endif
