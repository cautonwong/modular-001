/* Profile M static slot reservation for arc_diag_node. This translation unit
 * is compiled (not linked into core0) by the target build with the values from
 * product.toml [modules]; it proves the recipe reaches C and that the table is
 * MPU-aligned and heap-free. The resident core owns nd_mod_slot_table_t and
 * the 32-bit active_mask; this table only describes the reserved spans. */
#include <stddef.h>
#include <stdint.h>

#include "components/mod_abi/nd_mod_slot.h"

#ifndef ND_MOD_MAX_MODULES
#error "product.toml [modules] must define ND_MOD_MAX_MODULES"
#endif
#ifndef ND_MOD_SLOT_FLASH_BASE
#error "product.toml [modules] must define ND_MOD_SLOT_FLASH_BASE"
#endif
#ifndef ND_MOD_SLOT_FLASH_BYTES
#error "product.toml [modules] must define ND_MOD_SLOT_FLASH_BYTES"
#endif
#ifndef ND_MOD_SLOT_RAM_BASE
#error "product.toml [modules] must define ND_MOD_SLOT_RAM_BASE"
#endif
#ifndef ND_MOD_SLOT_RAM_BYTES
#error "product.toml [modules] must define ND_MOD_SLOT_RAM_BYTES"
#endif
#ifndef ND_MOD_MPU_ALIGN_BYTES
#error "product.toml [modules] must define ND_MOD_MPU_ALIGN_BYTES"
#endif

_Static_assert(ND_MOD_MAX_MODULES == 4,
               "arc_diag_node reserves four module slots; update the table "
               "and product.toml together");
_Static_assert(ND_MOD_MAX_MODULES <= ND_MOD_SLOT_MAX,
               "slot table must fit the 32-bit active_mask");
_Static_assert((ND_MOD_MPU_ALIGN_BYTES & (ND_MOD_MPU_ALIGN_BYTES - 1)) == 0,
               "MPU slot alignment must be a power of two");

#define ND_SLOT(i)                                                      \
    {                                                                   \
        (uintptr_t)ND_MOD_SLOT_FLASH_BASE                               \
            + (uintptr_t)(i) * (uintptr_t)ND_MOD_SLOT_FLASH_BYTES,      \
        (uint32_t)ND_MOD_SLOT_FLASH_BYTES,                              \
        (uintptr_t)ND_MOD_SLOT_RAM_BASE                                 \
            + (uintptr_t)(i) * (uintptr_t)ND_MOD_SLOT_RAM_BYTES,        \
        (uint32_t)ND_MOD_SLOT_RAM_BYTES                                 \
    }

static const nd_mod_slot_t k_module_slots[ND_MOD_MAX_MODULES]
    __attribute__((aligned(ND_MOD_MPU_ALIGN_BYTES))) = {
    ND_SLOT(0), ND_SLOT(1), ND_SLOT(2), ND_SLOT(3)
};

uint32_t nd_edge_ai_module_slot_count(void)
{
    return (uint32_t)ND_MOD_MAX_MODULES;
}

const nd_mod_slot_t *nd_edge_ai_module_slots(void)
{
    return k_module_slots;
}
