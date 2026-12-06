/* Profile M static slot reservation for arc_diag_node, linked into the live
 * core0 image. The slot descriptors and the ARMv8-M RBAR/RLAR pairs are
 * flash-resident constants derived from product.toml [modules]; the resident
 * core binds nd_mod_slot_table_t to them and the MPU is programmed from the
 * same table before module code can run. No heap, no mutable global. */
#include "module_slots.h"

#include <stddef.h>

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

/* Core 0 memory map, mirroring board/mcxn947_core0.ld and board.h. The linker
 * script owns placement and asserts the resident image stops before the slot
 * spans; these constants let the C table prove it is inside the same map. */
#define ND_CORE0_FLASH_BASE 0x00000000u
#define ND_CORE0_FLASH_BYTES 0x00080000u
#define ND_CORE0_RAM_BASE 0x20000000u
#define ND_CORE0_RAM_BYTES 0x00020000u
#define ND_CORE0_SHARED_BASE 0x20040000u

_Static_assert(ND_MOD_MAX_MODULES == 4,
               "arc_diag_node reserves four module slots; update the table "
               "and product.toml together");
_Static_assert(ND_MOD_MAX_MODULES <= ND_MOD_SLOT_MAX,
               "slot table must fit the 32-bit active_mask");
_Static_assert((ND_MOD_MPU_ALIGN_BYTES & (ND_MOD_MPU_ALIGN_BYTES - 1u)) == 0u,
               "MPU slot alignment must be a power of two");
_Static_assert(ND_MOD_SLOT_FLASH_BYTES >= ND_MOD_MPU_ALIGN_BYTES,
               "a flash slot is smaller than the MPU granule");
_Static_assert(ND_MOD_SLOT_RAM_BYTES >= ND_MOD_MPU_ALIGN_BYTES,
               "a RAM slot is smaller than the MPU granule");
_Static_assert(ND_MOD_SLOT_FLASH_BASE % ND_MOD_MPU_ALIGN_BYTES == 0u,
               "flash slots must be MPU aligned");
_Static_assert(ND_MOD_SLOT_FLASH_BYTES % ND_MOD_MPU_ALIGN_BYTES == 0u,
               "flash slot size must be a multiple of the MPU granule");
_Static_assert(ND_MOD_SLOT_RAM_BASE % ND_MOD_MPU_ALIGN_BYTES == 0u,
               "RAM slots must be MPU aligned");
_Static_assert(ND_MOD_SLOT_RAM_BYTES % ND_MOD_MPU_ALIGN_BYTES == 0u,
               "RAM slot size must be a multiple of the MPU granule");

#define ND_SLOT_FLASH_END \
    (ND_MOD_SLOT_FLASH_BASE + ND_MOD_MAX_MODULES * ND_MOD_SLOT_FLASH_BYTES)
#define ND_SLOT_RAM_END \
    (ND_MOD_SLOT_RAM_BASE + ND_MOD_MAX_MODULES * ND_MOD_SLOT_RAM_BYTES)

_Static_assert(ND_MOD_SLOT_FLASH_BASE >= ND_CORE0_FLASH_BASE,
               "module flash slots start below the core0 flash region");
_Static_assert(ND_SLOT_FLASH_END <= ND_CORE0_FLASH_BASE + ND_CORE0_FLASH_BYTES,
               "module flash slots run past the core0 flash region");
_Static_assert(ND_MOD_SLOT_RAM_BASE >= ND_CORE0_RAM_BASE,
               "module RAM slots start below the core0 RAM region");
_Static_assert(ND_SLOT_RAM_END <= ND_CORE0_RAM_BASE + ND_CORE0_RAM_BYTES,
               "module RAM slots run past the core0 RAM region");
_Static_assert(ND_SLOT_RAM_END <= ND_CORE0_SHARED_BASE,
               "module RAM slots overlap the shared IPC SRAM");

/* ARMv8-M RBAR: BASE[31:5], SH[4:3], AP[2:1], XN[0].
 * ARMv8-M RLAR: LIMIT[31:5], PXN[4], AttrIndx[3:1], EN[0].
 * AP[2:1] is 00 RW privileged-only, 01 RW any privilege, 10 RO
 * privileged-only, 11 RO any privilege. The slot regions must be usable by
 * unprivileged module code, so code is AP=0b11 (RO any) and data AP=0b01
 * (RW any); XN=0 on code and XN=1 on data complete the model.
 * MAIR0 index 0 is normal write-back/write-allocate (set by the SoC setup). */
#define ND_MPU_BASE_MASK 0xFFFFFFE0u
#define ND_MPU_LIMIT_MASK 0xFFFFFFE0u
#define ND_MPU_AP_RO_ANY ((uint32_t)3u << 1)
#define ND_MPU_AP_RW_ANY ((uint32_t)1u << 1)
#define ND_MPU_XN ((uint32_t)1u << 0)
#define ND_MPU_RLAR_EN ((uint32_t)1u << 0)

#define ND_MPU_CODE_RBAR(base) \
    (((uint32_t)(base) & ND_MPU_BASE_MASK) | ND_MPU_AP_RO_ANY)
#define ND_MPU_CODE_RLAR(base) \
    ((((uint32_t)(base) + ND_MOD_SLOT_FLASH_BYTES - 1u) \
          & ND_MPU_LIMIT_MASK) | ND_MPU_RLAR_EN)
#define ND_MPU_DATA_RBAR(base) \
    (((uint32_t)(base) & ND_MPU_BASE_MASK) | ND_MPU_AP_RW_ANY | ND_MPU_XN)
#define ND_MPU_DATA_RLAR(base) \
    ((((uint32_t)(base) + ND_MOD_SLOT_RAM_BYTES - 1u) \
          & ND_MPU_LIMIT_MASK) | ND_MPU_RLAR_EN)

_Static_assert((ND_MPU_AP_RO_ANY >> 1) == 0x3u,
               "code slots must use ARMv8-M AP=0b11 (RO any privilege)");
_Static_assert((ND_MPU_AP_RW_ANY >> 1) == 0x1u,
               "data slots must use ARMv8-M AP=0b01 (RW any privilege)");
_Static_assert((ND_MPU_CODE_RBAR(ND_MOD_SLOT_FLASH_BASE) & 0x7u) == 0x6u,
               "code RBAR must encode AP=0b11 with XN=0");
_Static_assert((ND_MPU_DATA_RBAR(ND_MOD_SLOT_RAM_BASE) & 0x7u) == 0x3u,
               "data RBAR must encode AP=0b01 with XN=1");

#define ND_MPU_CODE_REGION(base)                                          \
    { ND_MPU_CODE_RBAR(base), ND_MPU_CODE_RLAR(base) }

#define ND_MPU_DATA_REGION(base)                                          \
    { ND_MPU_DATA_RBAR(base), ND_MPU_DATA_RLAR(base) }

#define ND_SLOT(i)                                                       \
    {                                                                    \
        (uintptr_t)ND_MOD_SLOT_FLASH_BASE                                \
            + (uintptr_t)(i) * (uintptr_t)ND_MOD_SLOT_FLASH_BYTES,       \
        (uint32_t)ND_MOD_SLOT_FLASH_BYTES,                               \
        (uintptr_t)ND_MOD_SLOT_RAM_BASE                                  \
            + (uintptr_t)(i) * (uintptr_t)ND_MOD_SLOT_RAM_BYTES,         \
        (uint32_t)ND_MOD_SLOT_RAM_BYTES                                  \
    }

#define ND_SLOT_MPU(i)                                                   \
    ND_MPU_CODE_REGION(ND_MOD_SLOT_FLASH_BASE                            \
                       + (i) * ND_MOD_SLOT_FLASH_BYTES),                 \
    ND_MPU_DATA_REGION(ND_MOD_SLOT_RAM_BASE                              \
                       + (i) * ND_MOD_SLOT_RAM_BYTES)

static const nd_mod_slot_t k_module_slots[ND_MOD_MAX_MODULES]
    __attribute__((aligned(ND_MOD_MPU_ALIGN_BYTES))) = {
    ND_SLOT(0), ND_SLOT(1), ND_SLOT(2), ND_SLOT(3)
};

static const nd_mpu_region_t
    k_module_mpu_regions[ND_MOD_MAX_MODULES * 2u]
    __attribute__((aligned(ND_MOD_MPU_ALIGN_BYTES))) = {
    ND_SLOT_MPU(0), ND_SLOT_MPU(1), ND_SLOT_MPU(2), ND_SLOT_MPU(3)
};

const nd_mod_slot_t *nd_edge_ai_module_slots(void)
{
    return k_module_slots;
}

uint32_t nd_edge_ai_module_slot_count(void)
{
    return (uint32_t)ND_MOD_MAX_MODULES;
}

const nd_mpu_region_t *nd_edge_ai_module_mpu_regions(void)
{
    return k_module_mpu_regions;
}

uint32_t nd_edge_ai_module_mpu_region_count(void)
{
    return (uint32_t)(ND_MOD_MAX_MODULES * 2u);
}
