#ifndef ND_MOD_ABI_ND_MOD_SLOT_H
#define ND_MOD_ABI_ND_MOD_SLOT_H

#include <stddef.h>
#include <stdint.h>

#include "components/mod_abi/nd_mod_abi.h"

/* Caller-owned static slot table. The target composition root declares the
 * slot descriptors in .bss/.rodata from its product.toml reservation and
 * passes them here; this component allocates nothing and keeps no mutable
 * global. active_mask is the 32-bit bitmask the resident core uses for sleep
 * voting: a module fault clears only its own bit. fault_mask and restart_mask
 * carry the same per-slot bits through the containment state machine; at most
 * one of the three masks has a slot's bit set. */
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
    uint32_t fault_mask;
    uint32_t restart_mask;
} nd_mod_slot_table_t;

/* Per-module lifecycle. A MemManage/BusFault fault only moves an ACTIVE (or
 * RESTARTING) slot to FAULTED; RESTART moves FAULTED to RESTARTING, and only
 * a completed reload (START) makes it ACTIVE again. STOP unloads the slot
 * from any state. Unknown events leave the state unchanged and apply no
 * effect. */
typedef enum {
    ND_MOD_LIFECYCLE_INACTIVE = 0,
    ND_MOD_LIFECYCLE_ACTIVE,
    ND_MOD_LIFECYCLE_FAULTED,
    ND_MOD_LIFECYCLE_RESTARTING
} nd_mod_lifecycle_t;

typedef enum {
    ND_MOD_EVENT_START = 0,
    ND_MOD_EVENT_FAULT,
    ND_MOD_EVENT_RESTART,
    ND_MOD_EVENT_STOP
} nd_mod_event_t;

/* Effects the caller must execute after nd_mod_lifecycle_step. The table
 * helpers below apply the mask updates; an RTOS loader executes the matching
 * unload/reload/activate syscalls. */
#define ND_MOD_EFFECT_NONE 0u
#define ND_MOD_EFFECT_ISOLATE ((uint32_t)1u << 0)
#define ND_MOD_EFFECT_RELOAD ((uint32_t)1u << 1)
#define ND_MOD_EFFECT_ACTIVATE ((uint32_t)1u << 2)
#define ND_MOD_EFFECT_RELEASE ((uint32_t)1u << 3)

typedef struct {
    nd_mod_lifecycle_t state;
    uint32_t effects;
} nd_mod_transition_t;

/* Pure transition function: one state enum in, next state plus effects out. */
nd_mod_transition_t nd_mod_lifecycle_step(nd_mod_lifecycle_t state,
                                          nd_mod_event_t event);

/* Current lifecycle of one bound slot. Out-of-range indexes report INACTIVE
 * without touching memory. */
nd_mod_lifecycle_t nd_mod_slot_lifecycle(const nd_mod_slot_table_t *table,
                                         uint32_t index);

/* Bind a caller-owned table to 1..32 static slots. Returns 0 on success. */
int nd_mod_slot_table_init(nd_mod_slot_table_t *table,
                           const nd_mod_slot_t *slots, uint32_t count);

/* Mark one validated module active/inactive. Returns 0 on success. */
int nd_mod_slot_activate(nd_mod_slot_table_t *table, uint32_t index);
int nd_mod_slot_deactivate(nd_mod_slot_table_t *table, uint32_t index);

/* MemManage/BusFault path: move only this module to FAULTED and clear its
 * active bit. The resident core keeps running; the target restarts the module
 * from its own slot. */
int nd_mod_slot_isolate(nd_mod_slot_table_t *table, uint32_t index);

/* Step one slot through the containment state machine and apply the mask
 * effects. Returns 0 when the table/index is valid, -1 otherwise; an event
 * that is illegal in the current state is a no-op that still returns 0. */
int nd_mod_slot_event(nd_mod_slot_table_t *table, uint32_t index,
                      nd_mod_event_t event);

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

/* Capability ACL gate for one module syscall. Returns 1 only when the slot is
 * bound and active, the call id names a table entry and the granted mask
 * covers the method's required capability; every other case fails closed. */
int nd_mod_call_allowed(const nd_mod_slot_table_t *table, uint32_t index,
                        uint32_t call_id, uint32_t granted_caps);

/* Rewrite the stacked PC of an ARMv8-M exception frame (r0,r1,r2,r3,r12,lr,
 * pc,xpsr) to `resume`, so a MemManage return does not retry the faulting
 * instruction. The stacked PC carries no Thumb bit and xPSR.T must be 1.
 * Returns 0 on success, -1 for a NULL or misaligned frame. */
static inline int nd_mod_fault_rewrite_pc(uint32_t *frame, uint32_t resume)
{
    if (frame == NULL || (((uintptr_t)frame) & 3u) != 0u) {
        return -1;
    }
    frame[6] = resume & ~1u;
    frame[7] |= (1u << 24);
    return 0;
}

#endif /* ND_MOD_ABI_ND_MOD_SLOT_H */
