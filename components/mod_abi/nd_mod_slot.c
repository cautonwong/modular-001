#include "components/mod_abi/nd_mod_slot.h"

static uint32_t slot_bit(uint32_t index)
{
    return (uint32_t)1u << index;
}

/* Half-open range overlap; callers reject wrapping ranges first. */
static int ranges_overlap(uintptr_t first, uint32_t first_bytes,
                          uintptr_t second, uint32_t second_bytes)
{
    return first < second + second_bytes && second < first + first_bytes;
}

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
    /* Every range must be non-empty, must not wrap, and must not overlap
     * another slot's code or data range. */
    for (uint32_t index = 0u; index < count; index++) {
        const nd_mod_slot_t *slot = &slots[index];

        if (slot->flash_bytes == 0u || slot->ram_bytes == 0u
            || slot->flash_base > UINTPTR_MAX - slot->flash_bytes
            || slot->ram_base > UINTPTR_MAX - slot->ram_bytes) {
            return -1;
        }
        for (uint32_t other = index + 1u; other < count; other++) {
            const nd_mod_slot_t *peer = &slots[other];

            if (ranges_overlap(slot->flash_base, slot->flash_bytes,
                               peer->flash_base, peer->flash_bytes)
                || ranges_overlap(slot->ram_base, slot->ram_bytes,
                                  peer->ram_base, peer->ram_bytes)) {
                return -1;
            }
        }
    }
    table->slots = slots;
    table->count = count;
    table->active_mask = 0u;
    table->fault_mask = 0u;
    table->restart_mask = 0u;
    return 0;
}

nd_mod_transition_t nd_mod_lifecycle_step(nd_mod_lifecycle_t state,
                                          nd_mod_event_t event)
{
    nd_mod_transition_t next;

    next.state = state;
    next.effects = ND_MOD_EFFECT_NONE;
    switch (event) {
    case ND_MOD_EVENT_START:
        if (state == ND_MOD_LIFECYCLE_INACTIVE
            || state == ND_MOD_LIFECYCLE_RESTARTING) {
            next.state = ND_MOD_LIFECYCLE_ACTIVE;
            next.effects = ND_MOD_EFFECT_ACTIVATE;
        }
        break;
    case ND_MOD_EVENT_FAULT:
        if (state == ND_MOD_LIFECYCLE_ACTIVE
            || state == ND_MOD_LIFECYCLE_RESTARTING) {
            next.state = ND_MOD_LIFECYCLE_FAULTED;
            next.effects = ND_MOD_EFFECT_ISOLATE;
        }
        break;
    case ND_MOD_EVENT_RESTART:
        if (state == ND_MOD_LIFECYCLE_FAULTED) {
            next.state = ND_MOD_LIFECYCLE_RESTARTING;
            next.effects = ND_MOD_EFFECT_RELOAD;
        }
        break;
    case ND_MOD_EVENT_STOP:
        if (state != ND_MOD_LIFECYCLE_INACTIVE) {
            next.state = ND_MOD_LIFECYCLE_INACTIVE;
            next.effects = ND_MOD_EFFECT_RELEASE;
        }
        break;
    default:
        break;
    }
    return next;
}

nd_mod_lifecycle_t nd_mod_slot_lifecycle(const nd_mod_slot_table_t *table,
                                         uint32_t index)
{
    uint32_t bit;

    if (table == NULL || table->slots == NULL || index >= table->count) {
        return ND_MOD_LIFECYCLE_INACTIVE;
    }
    bit = slot_bit(index);
    if ((table->restart_mask & bit) != 0u) {
        return ND_MOD_LIFECYCLE_RESTARTING;
    }
    if ((table->fault_mask & bit) != 0u) {
        return ND_MOD_LIFECYCLE_FAULTED;
    }
    if ((table->active_mask & bit) != 0u) {
        return ND_MOD_LIFECYCLE_ACTIVE;
    }
    return ND_MOD_LIFECYCLE_INACTIVE;
}

int nd_mod_slot_event(nd_mod_slot_table_t *table, uint32_t index,
                      nd_mod_event_t event)
{
    nd_mod_transition_t step;
    uint32_t bit;

    if (table == NULL || table->slots == NULL || index >= table->count) {
        return -1;
    }
    step = nd_mod_lifecycle_step(nd_mod_slot_lifecycle(table, index), event);
    bit = slot_bit(index);
    if ((step.effects & ND_MOD_EFFECT_ISOLATE) != 0u) {
        table->active_mask &= ~bit;
        table->restart_mask &= ~bit;
        table->fault_mask |= bit;
    } else if ((step.effects & ND_MOD_EFFECT_RELOAD) != 0u) {
        table->active_mask &= ~bit;
        table->fault_mask &= ~bit;
        table->restart_mask |= bit;
    } else if ((step.effects & ND_MOD_EFFECT_ACTIVATE) != 0u) {
        table->fault_mask &= ~bit;
        table->restart_mask &= ~bit;
        table->active_mask |= bit;
    } else if ((step.effects & ND_MOD_EFFECT_RELEASE) != 0u) {
        table->active_mask &= ~bit;
        table->fault_mask &= ~bit;
        table->restart_mask &= ~bit;
    }
    return 0;
}

int nd_mod_slot_activate(nd_mod_slot_table_t *table, uint32_t index)
{
    return nd_mod_slot_event(table, index, ND_MOD_EVENT_START);
}

int nd_mod_slot_deactivate(nd_mod_slot_table_t *table, uint32_t index)
{
    return nd_mod_slot_event(table, index, ND_MOD_EVENT_STOP);
}

int nd_mod_slot_isolate(nd_mod_slot_table_t *table, uint32_t index)
{
    return nd_mod_slot_event(table, index, ND_MOD_EVENT_FAULT);
}

int nd_mod_slot_is_active(const nd_mod_slot_table_t *table, uint32_t index)
{
    if (table == NULL || table->slots == NULL || index >= table->count) {
        return 0;
    }
    return (table->active_mask & slot_bit(index)) != 0u;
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
    if (slot->ram_base > UINTPTR_MAX - slot->ram_bytes) {
        return 0;
    }
    return nd_mod_ptr_in_slot(slot->ram_base, (size_t)slot->ram_bytes, ptr,
                              len) ? 1 : 0;
}

int nd_mod_call_allowed(const nd_mod_slot_table_t *table, uint32_t index,
                        uint32_t call_id, uint32_t granted_caps)
{
    uint32_t required;

    if (table == NULL || table->slots == NULL || index >= table->count) {
        return 0;
    }
    if ((table->active_mask & slot_bit(index)) == 0u) {
        return 0;
    }
    if (call_id >= ND_MOD_ABI_ENTRY_COUNT) {
        return 0;
    }
    required = nd_mod_method_caps(call_id);
    return (required & ~granted_caps) == 0u ? 1 : 0;
}
