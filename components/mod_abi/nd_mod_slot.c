#include "components/mod_abi/nd_mod_slot.h"

int nd_mod_slot_table_init(nd_mod_slot_table_t *table,
                           const nd_mod_slot_t *slots, uint32_t count)
{
    if (table == NULL || slots == NULL) {
        return -1;
    }
    /* A zero count or more than 32 slots would make the 32-bit active_mask
     * ambiguous; both are rejected before any relocation. */
    if (count == 0u || count > ND_MOD_SLOT_MAX) {
        return -1;
    }
    table->slots = slots;
    table->count = count;
    table->active_mask = 0u;
    return 0;
}

int nd_mod_slot_activate(nd_mod_slot_table_t *table, uint32_t index)
{
    if (table == NULL || table->slots == NULL || index >= table->count) {
        return -1;
    }
    table->active_mask |= (uint32_t)1u << index;
    return 0;
}

int nd_mod_slot_deactivate(nd_mod_slot_table_t *table, uint32_t index)
{
    if (table == NULL || table->slots == NULL || index >= table->count) {
        return -1;
    }
    table->active_mask &= ~((uint32_t)1u << index);
    return 0;
}

int nd_mod_slot_isolate(nd_mod_slot_table_t *table, uint32_t index)
{
    return nd_mod_slot_deactivate(table, index);
}

int nd_mod_slot_is_active(const nd_mod_slot_table_t *table, uint32_t index)
{
    if (table == NULL || table->slots == NULL || index >= table->count) {
        return 0;
    }
    return (table->active_mask & ((uint32_t)1u << index)) != 0u;
}

uint32_t nd_mod_slot_active_mask(const nd_mod_slot_table_t *table)
{
    if (table == NULL) {
        return 0u;
    }
    return table->active_mask;
}

int nd_mod_slot_image_fits(const nd_mod_slot_table_t *table, uint32_t index,
                           uint32_t flash_bytes, uint32_t ram_bytes)
{
    const nd_mod_slot_t *slot;

    if (table == NULL || table->slots == NULL || index >= table->count) {
        return 0;
    }
    slot = &table->slots[index];
    return flash_bytes <= slot->flash_bytes && ram_bytes <= slot->ram_bytes;
}

int nd_mod_slot_ptr_valid(const nd_mod_slot_table_t *table, uint32_t index,
                          uintptr_t ptr, size_t len)
{
    const nd_mod_slot_t *slot;

    if (table == NULL || table->slots == NULL || index >= table->count) {
        return 0;
    }
    slot = &table->slots[index];
    return nd_mod_ptr_in_slot(slot->ram_base, (size_t)slot->ram_bytes, ptr,
                              len) ? 1 : 0;
}
