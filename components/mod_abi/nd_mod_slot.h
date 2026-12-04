#ifndef ND_MOD_ABI_ND_MOD_SLOT_H
#define ND_MOD_ABI_ND_MOD_SLOT_H

#include <stddef.h>
#include <stdint.h>

#include "components/mod_abi/nd_mod_abi.h"

/* Caller-owned static slot table. The target composition root declares the
 * slot descriptors in .bss/.rodata from its product.toml reservation and
 * passes them here; this component allocates nothing and keeps no mutable
 * global. active_mask is the 32-bit bitmask the resident core uses for sleep
 * voting: a module fault clears only its own bit. */
#define ND_MOD_SLOT_MAX 32u

typedef struct {
    uintptr_t flash_base;
    uint32_t flash_bytes;
    uintptr_t ram_base;
    uint32_t ram_bytes;
} nd_mod_slot_t;

typedef struct {
    const nd_mod_slot_t *slots;
    uint32_t count;
    uint32_t active_mask;
} nd_mod_slot_table_t;

/* Bind a caller-owned table to 1..32 static slots. Returns 0 on success. */
int nd_mod_slot_table_init(nd_mod_slot_table_t *table,
                           const nd_mod_slot_t *slots, uint32_t count);

/* Mark one validated module active/inactive. Returns 0 on success. */
int nd_mod_slot_activate(nd_mod_slot_table_t *table, uint32_t index);
int nd_mod_slot_deactivate(nd_mod_slot_table_t *table, uint32_t index);

/* MemManage/BusFault path: clear only this module's bit. The resident core
 * keeps running; the target restarts the module from its own slot. */
int nd_mod_slot_isolate(nd_mod_slot_table_t *table, uint32_t index);

int nd_mod_slot_is_active(const nd_mod_slot_table_t *table, uint32_t index);
uint32_t nd_mod_slot_active_mask(const nd_mod_slot_table_t *table);

/* Pre-relocation capacity check against the reserved slot. */
int nd_mod_slot_image_fits(const nd_mod_slot_table_t *table, uint32_t index,
                           uint32_t flash_bytes, uint32_t ram_bytes);

/* Cross-boundary syscall pointer argument check. Every module-provided
 * pointer/offset pair is resolved through this before the resident core
 * dereferences it. */
int nd_mod_slot_ptr_valid(const nd_mod_slot_table_t *table, uint32_t index,
                          uintptr_t ptr, size_t len);

#endif /* ND_MOD_ABI_ND_MOD_SLOT_H */
